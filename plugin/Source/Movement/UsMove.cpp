/* UltraSam - V1's movement: the game side of the rules. See UsMove.h. */
#include "StdH.h"
#include "GameTime.h"
#include "HitLog.h"
#include "Knockback.h"
#include "UsMove.h"
#include "UkRules.h"
#include "Keys.h"
#include "Feel.h"
#include "Movement.h"
#include "SBridge.h"
#include "Player.h"
#include "Physics.h"
#include "RayGrid.h"
#include "UsWeapons.h"
#include "Damage.h"
#include "Gasoline.h"
#include "Nailgun.h"
#include "Perf.h"
#include "Finite.h"
#include "Strazh.h"
#include <vector>

#include <stdio.h>

namespace usmove {

rules::Settings _settings = rules::V1;
INDEX us_bMove = TRUE;
INDEX us_bMoveDebug = US_DEV_ON;   // (the players' build: off - D-050)

static rules::Memory _mem;
// the uk preset: ULTRAKILL's own rules (UkRules.h, D-026) instead of the hand-tuned ones
INDEX us_bUkPreset = TRUE;
static BOOL _bUk = FALSE;
static ukrules::Memory _ukMem;
static INDEX _ctTrace = 0;
static FILE *_fTrace = NULL;
static ULONG _ctTicks = 0, _ctJumps = 0, _ctDashes = 0, _ctRefused = 0, _ctSlides = 0, _ctSlideJumps = 0;
static ULONG _ctSlams = 0, _ctBounces = 0, _ctWallJumps = 0, _ctStored = 0;
static ULONG _ctDashJumps = 0, _ctDashStored = 0, _ctDashExtended = 0, _ctSsj = 0;
static ULONG _ctEnemySteps = 0;
static BOOL _bDucked = FALSE;
static INDEX _iSamState = -1;
static FLOAT _fSamFall = 0.0f;
static ULONG _ctAirSlides = 0, _ctDives = 0, _actSlamExits[4] = { 0, 0, 0, 0 };
static FLOAT _fLastDiveSpeed = 0.0f;
// the debug line (P4): times of the game (s), the last landing's, the slide key's and the jump's last presses
static FLOAT _tmLanded = -1000.0f, _tmCtrl = -1000.0f, _tmSpace = -1000.0f, _tmSlideBegan = -1000.0f;
static CTString _strDebug = "";
static BOOL _bWasGroundSliding = FALSE;
static FLOAT _fLastSsjBonus = 0.0f;
static BOOL _bInvulnerable = FALSE;
static BOOL _bSlamStored = FALSE;
static BOOL _bReached = FALSE;   // this tick's ground was the GroundCheck's reach, not the engine's (FindFloor)
// Sam's jump mark as last seen, whether the core set it (our res.bJumped), how often something else did
static FLOAT _tmJumpMark = -1000.0f;
static BOOL _bMarkOurs = FALSE;
static ULONG _ctForeignMarks = 0;
static BOOL _bWall = FALSE, _bClinging = FALSE;
static INDEX _iWallJumpsLeft = 0;
static FLOAT _fSpeed = 0.0f, _fTopSpeed = 0.0f, _fLastSlamFall = 0.0f;
static BOOL _bGround = FALSE, _bDashing = FALSE, _bSliding = FALSE, _bSlamming = FALSE;
static FLOAT _fStamina = 0.0f;
static FLOAT3D _vVelocity(0, 0, 0);
static FLOAT3D _vRideVelocity(0, 0, 0);   // m/s: the rocket he rides', this tick (none off it) - PlayerVelocity
static FLOAT3D _vPush(0, 0, 0);   // m/s added to the player's at the next tick (Push)
static BOOL _bLaunch = FALSE;     // the next tick's velocity this, whatever it was (Launch)
static FLOAT3D _vLaunch(0, 0, 0);
// the next tick's velocity this, nothing else of it touched (SetVelocity: the Whiplash's - HookArm sets rb.velocity);
// pulled: off the ground, held to that velocity the whole tick
static BOOL _bSetVel = FALSE, _bPulledNext = FALSE;
static FLOAT3D _vSetVel(0, 0, 0);
static FLOAT _tmLaunched = -1000.0f;
static FLOAT _fLaunchWind = -1.0f;   // the launch's wind (a rocket jump's 0.75), -1 none
static BOOL _bWalking = FALSE;
static BOOL _bDashKey = FALSE, _bSlideKey = FALSE;

void SetKeys(BOOL bDash, BOOL bSlide) {
  _bDashKey = bDash;
  _bSlideKey = bSlide;
};

// (the game side's own numbers: what the uk rules need of them - its WallCheck reaches 0.4 u past the body)
// Sam's step up (the engine climbs steps up to it walking) as found, while the uk preset has it at ULTRAKILL's: its
// ClimbStep lifts the player up to 2.1 u onto what he walks into (Sam's own is lower)
static FLOAT _fSamStepUp = -1.0f;
static ULONG _ulStepUpOf = 0;

static void StepUp(CEntity *pen) {
  CMovableEntity *pmen = (CMovableEntity *)pen;
  if (pen->en_ulID != _ulStepUpOf) {
    _ulStepUpOf = pen->en_ulID;
    _fSamStepUp = -1.0f;
  }
  if (_bUk) {
    if (_fSamStepUp < 0.0f) _fSamStepUp = pmen->en_fStepUpHeight;
    pmen->en_fStepUpHeight = 2.1f * _settings.fUnit;
  } else if (_fSamStepUp >= 0.0f) {
    pmen->en_fStepUpHeight = _fSamStepUp;
    _fSamStepUp = -1.0f;
  }
};

static void SetUk(BOOL bUk) {
  _bUk = bUk;
  us_bUkPreset = bUk;
  _settings = rules::V1;
  if (bUk) _settings.fWallReach = 0.4f;
  memset(&_ukMem, 0, sizeof(_ukMem));
  feel::ApplyPreset(bUk);
  // (water: ULTRAKILL's V1 walks in it as on land - a quarter of the gravity, sinking no faster than 8 u/s
  // (Water.ApplyWaterForces, UkRules); no swimming, however deep (D-053). Sam's swimming kept for "ours" - the owner,
  // 2026-11-04, after the tester's "water physics...": "делаем", then on deep water: "Пофиг везде как в ук")
  movement::TakeWater(bUk);
};

BOOL ApplyPreset(const char *strName) {
  if (strcmp(strName, "ours") == 0) {
    SetUk(FALSE);
    US_LOG(SB_TAG " preset ours: the movement's and the camera's numbers as tuned by hand\n");
    return TRUE;
  }
  if (strcmp(strName, "uk") == 0) {
    SetUk(TRUE);
    US_LOG(SB_TAG " preset uk: ULTRAKILL's movement, camera and steps as its code has them (UkRules, D-026)\n");
    return TRUE;
  }
  US_LOG(SB_TAG " preset %s: none (ours, uk)\n", strName);
  return FALSE;
};

BOOL Uk(void) { return _bUk; };


void SetStamina(FLOAT fBars) {
  _mem.bStarted = TRUE;
  _mem.fStamina = fBars;
  if (_ukMem.bStarted) _ukMem.fStamina = fBars;
  _fStamina = fBars;
};

static void Trace(CEntity *pen, const FLOAT3D &vEnd, BOOL bGround, BOOL bJumped) {
  if (_ctTrace <= 0) return;
  if (_fTrace == NULL) {
    char strTemp[MAX_PATH];
    GetTempPathA(MAX_PATH, strTemp);
    CTString strDir = CTString(strTemp) + SB_TEMP_DIR;
    CreateDirectoryA(strDir.str_String, NULL);
    CTString strFile = strDir + "\\trace.csv";
    _fTrace = fopen(strFile.str_String, "w");
    if (_fTrace == NULL) {
      _ctTrace = 0;
      return;
    }
    fprintf(_fTrace, "tick,x,y,z,vx,vy,vz,ground,jumped,hspeed_u,taken,dashing,stamina,health,sliding,slamming,wall,clinging,walljumps_left,stored,reached,view_down,view_roll,box,ducked,dn,up,immersion\n");
  }
  const CMovableEntity *pmen = (const CMovableEntity *)pen;
  const FLOAT3D vPos = pen->GetPlacement().pl_PositionVector;
  const FLOAT3D vUp = -pmen->en_vGravityDir;
  const FLOAT fH = (vEnd - vUp * (vEnd % vUp)).Length() / _settings.fUnit;
  const CCollisionInfo *pciBox = pen->en_pciCollisionInfo;
  const FLOAT fBox = pciBox != NULL ? pciBox->ci_fMaxHeight - pciBox->ci_fMinHeight : 0.0f;
  // (dn, up, immersion: the contents at his feet and head as the engine found them last - its TestFields)
  fprintf(_fTrace, "%.2f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%d,%.3f,%d,%d,%.3f,%.2f,%d,%d,%d,%d,%d,%d,%d,%.3f,%.2f,%.3f,%d,%d,%d,%.3f\n", _pTimer->CurrentTick(),
    vPos(1), vPos(2), vPos(3), vEnd(1), vEnd(2), vEnd(3), bGround ? 1 : 0, bJumped ? 1 : 0, fH, us_bMove ? 1 : 0,
    _bDashing ? 1 : 0, _fStamina, ((CLiveEntity *)pen)->en_fHealth, _bSliding ? 1 : 0, _bSlamming ? 1 : 0, _bWall ? 1 : 0,
    _bClinging ? 1 : 0, _iWallJumpsLeft, _bSlamStored ? 1 : 0, _bReached ? 1 : 0, feel::ViewDown(), feel::ViewRoll(), fBox, player::PropIndex(pen, player::PROP_STATE, -1),
    pmen->en_iDnContent, pmen->en_iUpContent, pmen->en_fImmersionFactor);
  if (--_ctTrace <= 0) {
    fclose(_fTrace);
    _fTrace = NULL;
    US_LOG(SB_TAG " trace written\n");
  }
};

void TraceTicks(INDEX ctTicks) {
  if (_fTrace != NULL) {
    fclose(_fTrace);
    _fTrace = NULL;
  }
  _ctTrace = ctTicks;
};

INDEX us_bFloorHurts = TRUE;
INDEX us_bFloorCarries = TRUE;
INDEX us_bFloorTouch = TRUE;

// The wall V1 touches, if any: rays from the middle of his collision box along 8 headings, as far as his collision spheres'
// radius and fWallReach more (ULTRAKILL's WallCheck sphere is as wide as the player: touching); brushes only, near
// upright polygons facing him. The nearest one's normal, horizontal.
// (the wall FindWall found: where, its surface - for the wall scrape's effect)
static FLOAT3D _vWallHit(0, 0, 0);
static INDEX _iWallSurface = -1;
static const CBrushPolygon *_pbpoWall = NULL;   // ... and whose surface it is (this tick's only)
static INDEX _iFoundSurface = -1;   // the floor's FindFloor found: its polygon's
static CEntity *_penFoundFloor = NULL;   // ... and whose it is (this tick's only)
static CBrushPolygon *_pbpoFoundFloor = NULL;
static ULONG _ctCarried = 0;        // ticks a floor took him with it
// the polygon of a brush of its own he touched last (only compared), when he was last on it; a touch's push this tick (m/s)
static CBrushPolygon *_pbpoTouched = NULL;
static TIME _tmOnTouched = -1.0f, _tmTouch = -1.0f;
static FLOAT _fTouchDown = 0.0f;
static ULONG _ctTouches = 0;

static BOOL FindWall(CEntity *pen, const FLOAT3D &vUp, FLOAT3D &vNormal) {
  const CCollisionInfo *pci = pen->en_pciCollisionInfo;
  if (pci == NULL || pci->ci_absSpheres.Count() == 0) return FALSE;
  const FLOAT fReach = pci->ci_absSpheres[0].ms_fR + _settings.fWallReach * _settings.fUnit;
  const FLOAT3D vMid = pen->GetPlacement().pl_PositionVector + vUp * ((pci->ci_fMinHeight + pci->ci_fMaxHeight) * 0.5f);
  // two horizontal axes
  FLOAT3D vX = Abs(vUp(1)) < 0.9f ? FLOAT3D(1, 0, 0) : FLOAT3D(0, 0, 1);
  vX = (vX - vUp * (vX % vUp)).SafeNormalize();
  const FLOAT3D vY = vUp * vX;
  FLOAT fBest = 1e9f;
  for (INDEX i = 0; i < 8; i++) {
    const FLOAT a = i * 45.0f;
    const FLOAT3D vDir = vX * Cos(a) + vY * Sin(a);
    CCastRay cr(pen, vMid, vMid + vDir * fReach);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
    cr.cr_bPhysical = TRUE;
    raygrid::Cast(pen->GetWorld(), cr);
    if (cr.cr_penHit == NULL || cr.cr_pbpoBrushPolygon == NULL || cr.cr_fHitDistance >= fBest) continue;
    FLOAT3D vN = FLOAT3D(cr.cr_pbpoBrushPolygon->bpo_pbplPlane->bpl_plAbsolute);
    if (Abs(vN % vUp) >= 0.3f || (vN % vDir) >= 0.0f) continue;
    vN -= vUp * (vN % vUp);
    vNormal = vN.SafeNormalize();
    fBest = cr.cr_fHitDistance;
    _vWallHit = cr.cr_vHit;
    _iWallSurface = cr.cr_pbpoBrushPolygon->bpo_bppProperties.bpp_ubSurfaceType;
    _pbpoWall = cr.cr_pbpoBrushPolygon;
  }
  return fBest < 1e8f;
};

// A walkable floor within fGroundReach under his feet, if any: ULTRAKILL's GroundCheck reaches that far below the player
// (saved data), so a gentle slope going down or a seam doesn't take V1 off the ground - in Sam's engine the slightest
// downhill has him in the air for a tick, and a dash into a slide or a jump there failed (the owner, 2026-10-18).
// Five rays down: the middle and four at the GroundCheck's radius (0.25 x 0.85 u); the nearest walkable one's normal.
static BOOL FindFloor(CEntity *pen, const FLOAT3D &vUp, FLOAT3D &vNormal, FLOAT &fGap) {
  const FLOAT u = _settings.fUnit;
  const FLOAT fReach = _settings.fGroundReach * u;
  if (fReach <= 0.0f) return FALSE;
  const FLOAT3D vFeet = pen->GetPlacement().pl_PositionVector;
  FLOAT3D vX = Abs(vUp(1)) < 0.9f ? FLOAT3D(1, 0, 0) : FLOAT3D(0, 0, 1);
  vX = (vX - vUp * (vX % vUp)).SafeNormalize();
  const FLOAT3D vY = vUp * vX;
  const FLOAT fR = 0.25f * 0.85f * u;
  const FLOAT3D avOff[5] = { FLOAT3D(0, 0, 0), vX * fR, -vX * fR, vY * fR, -vY * fR };
  FLOAT fBest = 1e9f;
  for (INDEX i = 0; i < 5; i++) {
    const FLOAT3D vFrom = vFeet + avOff[i] + vUp * (0.05f * u);
    CCastRay cr(pen, vFrom, vFrom - vUp * (fReach + 0.05f * u));
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
    cr.cr_bPhysical = TRUE;
    raygrid::Cast(pen->GetWorld(), cr);
    if (cr.cr_penHit == NULL || cr.cr_pbpoBrushPolygon == NULL || cr.cr_fHitDistance >= fBest) continue;
    const FLOAT3D vN = FLOAT3D(cr.cr_pbpoBrushPolygon->bpo_pbplPlane->bpl_plAbsolute);
    if ((vN % vUp) < _settings.fWalkable) continue;
    vNormal = vN;
    fBest = cr.cr_fHitDistance;
    _iFoundSurface = cr.cr_pbpoBrushPolygon->bpo_bppProperties.bpp_ubSurfaceType;
    _penFoundFloor = cr.cr_penHit;
    _pbpoFoundFloor = cr.cr_pbpoBrushPolygon;
  }
  // (the gap under the feet: the rays start a little over them)
  fGap = Max(fBest - 0.05f * u, 0.0f);
  return fBest < 1e8f;
};

// The wall along the keys (ULTRAKILL's cling looks for it with a ray of 1 u from the middle of the body, 0.5 u past it).
static BOOL WallAhead(CEntity *pen, const FLOAT3D &vUp, const FLOAT3D &vWish) {
  const CCollisionInfo *pci = pen->en_pciCollisionInfo;
  if (pci == NULL || pci->ci_absSpheres.Count() == 0 || vWish.Length() < 0.01f) return FALSE;
  const FLOAT fReach = pci->ci_absSpheres[0].ms_fR + 0.5f * _settings.fUnit;
  const FLOAT3D vMid = pen->GetPlacement().pl_PositionVector + vUp * ((pci->ci_fMinHeight + pci->ci_fMaxHeight) * 0.5f);
  CCastRay cr(pen, vMid, vMid + vWish * fReach);
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
  cr.cr_bPhysical = TRUE;
  raygrid::Cast(pen->GetWorld(), cr);
  return cr.cr_penHit != NULL && cr.cr_pbpoBrushPolygon != NULL;
};

// A live enemy within ULTRAKILL's reach for a jump off it in the air (Enemy Step): a sphere of 2.5 u round a point
// 1.4 u over the feet (its WallCheck's), touching the enemy's collision.
static BOOL EnemyNear(CEntity *pen, const FLOAT3D &vUp) {
  const FLOAT u = _settings.fUnit;
  const FLOAT3D vAt = pen->GetPlacement().pl_PositionVector + vUp * (1.4f * u);
  const FLOAT fReach = 2.5f * u;
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penOther = iten;
    if (penOther == pen || !(penOther->GetFlags() & ENF_ALIVE)) continue;
    const CCollisionInfo *pci = penOther->en_pciCollisionInfo;
    if (pci == NULL) continue;
    // (near enough to look closer)
    if ((penOther->GetPlacement().pl_PositionVector - vAt).Length() > fReach + 20.0f) continue;
    if (!UsEnemy(penOther)) continue;
    for (INDEX i = 0; i < pci->ci_absSpheres.Count(); i++) {
      const CMovingSphere &ms = pci->ci_absSpheres[i];
      if ((ms.ms_vCenter - vAt).Length() - ms.ms_fR < fReach) return TRUE;
    }
  }
  return FALSE;
};

// The feet in water and the head out of it (ULTRAKILL's GroundCheck finds water under a falling slide by a ray; Sam's
// engine tells the content at the feet and at the head).
// His feet in water (Sam's engine: the content at the feet swimmable).
static BOOL InWater(CEntity *pen) {
  if (!(pen->GetPhysicsFlags() & EPF_MOVABLE)) return FALSE;
  const CMovableEntity *pm = (const CMovableEntity *)pen;
  const CStaticArray<CContentType> &act = pen->GetWorld()->wo_actContentTypes;
  const INDEX iDn = pm->en_iDnContent;
  return iDn >= 0 && iDn < act.Count() && (act[iDn].ct_ulFlags & CTF_SWIMABLE);
};

static BOOL WaterUnder(CEntity *pen) {
  if (!(pen->GetPhysicsFlags() & EPF_MOVABLE)) return FALSE;
  const CMovableEntity *pm = (const CMovableEntity *)pen;
  const CStaticArray<CContentType> &act = pen->GetWorld()->wo_actContentTypes;
  const INDEX iDn = pm->en_iDnContent, iUp = pm->en_iUpContent;
  if (iDn < 0 || iDn >= act.Count() || iUp < 0 || iUp >= act.Count()) return FALSE;
  return (act[iDn].ct_ulFlags & CTF_SWIMABLE) && !(act[iUp].ct_ulFlags & CTF_SWIMABLE);
};

// ULTRAKILL lets V1 through enemies while he slides or slams (NewMovement: the player's layer and the enemies' don't
// collide then): his box stops testing models meanwhile - and gets it back once he's out of them all.
static const ULONG ECF_TEST_MODELS = (1UL << 1) << ECB_TEST;   // (Flags.h ECBI_MODEL)
static const ULONG ECF_TEST_BRUSHES = (1UL << 0) << ECB_TEST;  // (ECBI_BRUSH)
static const ULONG ECF_IS_MODEL = (1UL << 1) << ECB_IS;
INDEX us_bThroughFlags = TRUE;
// (dev) 1: on a rocket his own velocity none - only his place goes with it (ULTRAKILL's Grenade.FixedUpdate: the rider's
// rb.velocity zeroed each step, his position set over it in LateUpdate); 0: as till 2026-11-28 - the rocket's velocity his
INDEX us_bRideStill = TRUE;
static BOOL _bThrough = FALSE;
static ULONG _ctThrough = 0, _ctSkims = 0, _ctThroughRestored = 0;
static BOOL _bInWater = FALSE;
static BOOL _bFrictionless = FALSE;
static CTString _strInEnemy = "";   // (the enemy he was last found inside)

static BOOL InEnemy(CEntity *pen) {
  // (boxes: a still entity's absolute spheres aren't kept up to date - only a moving one's)
  FLOATaabbox3D boxP;
  pen->GetBoundingBox(boxP);
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (penE == pen || !(penE->GetFlags() & ENF_ALIVE) || !UsEnemy(penE)) continue;
    if ((penE->GetPlacement().pl_PositionVector - pen->GetPlacement().pl_PositionVector).Length() > 30.0f) continue;
    FLOATaabbox3D boxE;
    penE->GetBoundingBox(boxE);
    if (boxP.HasContactWith(boxE)) {
      _strInEnemy.PrintF("%s #%u", penE->GetClass()->ec_pdecDLLClass->dec_strName, penE->en_ulID);
      return TRUE;
    }
  }
  return FALSE;
};

static void ThroughEnemies(CEntity *pen, BOOL bWant) {
  const ULONG ul = pen->GetCollisionFlags();
  if (bWant) {
    if (ul & ECF_TEST_MODELS) {
      pen->SetCollisionFlags(ul & ~ECF_TEST_MODELS);
      _bThrough = TRUE;
      _ctThrough++;
    }
    return;
  }
  // (through as his box has it, not only as we left it: a save made mid-slide - a checkpoint gone through sliding -
  // brings his box back not testing models, and ours none the wiser kept him a ghost to enemies (the owner,
  // 2026-11-03: "enemies pass through me"). His box as a live model's with brushes tested, models not: ours - Sam's
  // ghost and his not-connected dummy have the brushes off too)
  const BOOL bFlags = us_bThroughFlags && (ul & ECF_IS_MODEL) && (ul & ECF_TEST_BRUSHES) && !(ul & ECF_TEST_MODELS);
  if ((!_bThrough && !bFlags) || InEnemy(pen)) return;
  if (!_bThrough) _ctThroughRestored++;
  pen->SetCollisionFlags(ul | ECF_TEST_MODELS);
  _bThrough = FALSE;
};

// ULTRAKILL's slam into enemies (its GroundCheck while heavyFall): a sphere of 1.25 u swept 3 u down from the feet each
// physics step - here each tick, swept on as far as the tick takes it; each enemy it touches once a slam, no wall
// between: 2 (x K_DMG, an impact - the style's GROUND SLAM). TRUE: one of them lived (a bounce off it, the rules').
static std::vector<ULONG> _aulSlamHit;
static ULONG _ctSlamHits = 0, _ctSlamBounces = 0;
static CTString _strSlamHit = "none";

// ULTRAKILL's slam shockwave (GroundCheck's shockwave, the slide key held through the landing - its PhysicalShockwave): a
// ring from the feet, solid (its convex trigger), 1.25 u up and down, growing 75 u/s from 1 u until past 12 u; each live
// enemy it reaches thrown up once - its force 5000 x 2.25 x the slam's force, dealt as 2 x that up with no damage, its
// KnockBack's force / 100 / 10 a velocity change: 22.5 u/s for each of the slam's force (an enemy in the air 1 u/s more,
// one going down stopped first). No wall stops it (a trigger).
struct Wave {
  BOOL bOn;
  FLOAT3D vAt, vUp;
  FLOAT fRadius, fUp;   // u; u/s up it gives
  std::vector<ULONG> aulHit;
};
static Wave _wave = { FALSE, FLOAT3D(0, 0, 0), FLOAT3D(0, 1, 0), 0.0f, 0.0f, std::vector<ULONG>() };
static ULONG _ctWaves = 0, _ctLaunched = 0;
static CTString _strLaunched = "none";
// Thrown, out of its own control until it lands (its KnockBack: the NavMeshAgent off, the rigidbody falling): its fall
// kept ballistic under its own gravity - Sam's AI walking it doesn't eat its rise
struct Thrown { ULONG ulID; FLOAT fUp; FLOAT tmFrom; };
static std::vector<Thrown> _athrown;

static void KeepThrown(CEntity *pen) {
  const FLOAT dt = _pTimer->TickQuantum, tmNow = _pTimer->CurrentTick();
  for (INDEX i = (INDEX)_athrown.size() - 1; i >= 0; i--) {
    Thrown &th = _athrown[i];
    CEntity *penE = physics::FindEntity(th.ulID);
    const BOOL bGone = penE == NULL || !(penE->GetFlags() & ENF_ALIVE) || !(penE->GetPhysicsFlags() & EPF_MOVABLE);
    CMovableEntity *pm = bGone ? NULL : (CMovableEntity *)penE;
    // (landed - a moment after the throw - or too long: its own again)
    if (bGone || tmNow - th.tmFrom > 5.0f || (tmNow - th.tmFrom > 0.15f && pm->en_penReference != NULL)) {
      _athrown.erase(_athrown.begin() + i);
      continue;
    }
    th.fUp -= pm->en_fGravityA * dt;
    const FLOAT fNow = pm->en_vCurrentTranslationAbsolute % _wave.vUp;
    if (fNow < th.fUp) pm->GiveImpulseTranslationAbsolute(_wave.vUp * (th.fUp - fNow));
    else th.fUp = fNow;
  }
};

// (the last one thrown: how high it rose - its height over where it was, at most, the next 3 s)
static ULONG _ulRose = 0;
static FLOAT _fRoseFrom = 0.0f, _fRose = 0.0f, _tmRoseUntil = -1.0f;

static void WatchRise(CEntity *pen) {
  if (_ulRose == 0 || _pTimer->CurrentTick() > _tmRoseUntil) return;
  CEntity *penE = physics::FindEntity(_ulRose);
  if (penE == NULL) return;
  _fRose = Max(_fRose, (penE->GetPlacement().pl_PositionVector % _wave.vUp) - _fRoseFrom);
};

static void StartWave(CEntity *pen, const FLOAT3D &vUp, FLOAT fSlamForce) {
  _wave.bOn = TRUE;
  _wave.vAt = pen->GetPlacement().pl_PositionVector;
  _wave.vUp = vUp;
  _wave.fRadius = 1.0f;
  _wave.fUp = 2.0f * 5000.0f * 2.25f * fSlamForce / 1000.0f;
  _wave.aulHit.clear();
  _ctWaves++;
};

void Shockwave(const FLOAT3D &vAt, const FLOAT3D &vUp, FLOAT fUpSpeed) {
  _wave.bOn = TRUE;
  _wave.vAt = vAt;
  _wave.vUp = vUp;
  _wave.fRadius = 1.0f;
  _wave.fUp = fUpSpeed;
  _wave.aulHit.clear();
  _ctWaves++;
};

static void StepWave(CEntity *pen) {
  if (!_wave.bOn || pen == NULL) return;
  const FLOAT u = _settings.fUnit;
  const FLOAT3D &vUp = _wave.vUp;
  _wave.fRadius += 75.0f * _pTimer->TickQuantum;
  const FLOAT fR = Min(_wave.fRadius, 12.0f) * u, fHalf = 1.25f * u;
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (penE == pen || !(penE->GetFlags() & ENF_ALIVE) || !UsEnemy(penE)) continue;
    if (!(penE->GetPhysicsFlags() & EPF_MOVABLE)) continue;
    BOOL bSeen = FALSE;
    for (size_t i = 0; i < _wave.aulHit.size(); i++) bSeen |= _wave.aulHit[i] == penE->en_ulID;
    if (bSeen) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    // (up and down: the box's reach along the up within the ring's height)
    FLOAT fLo = 1e9f, fHi = -1e9f;
    for (INDEX c = 0; c < 8; c++) {
      const FLOAT3D vC((c & 1) ? box.Max()(1) : box.Min()(1), (c & 2) ? box.Max()(2) : box.Min()(2),
        (c & 4) ? box.Max()(3) : box.Min()(3));
      const FLOAT f = (vC - _wave.vAt) % vUp;
      fLo = Min(fLo, f);
      fHi = Max(fHi, f);
    }
    if (fHi < -fHalf || fLo > fHalf) continue;
    // (across: the box's point nearest the middle, along the floor)
    FLOAT3D vNear;
    for (INDEX k = 1; k <= 3; k++) vNear(k) = Clamp(_wave.vAt(k), box.Min()(k), box.Max()(k));
    FLOAT3D vAcross = vNear - _wave.vAt;
    vAcross -= vUp * (vAcross % vUp);
    if (vAcross.Length() > fR) continue;
    _wave.aulHit.push_back(penE->en_ulID);
    CMovableEntity *pm = (CMovableEntity *)penE;
    const FLOAT fNow = pm->en_vCurrentTranslationAbsolute % vUp;
    const BOOL bAir = pm->en_penReference == NULL;
    const FLOAT fWant = Max(fNow, 0.0f) + (_wave.fUp + (bAir ? 1.0f : 0.0f)) * u;
    pm->GiveImpulseTranslationAbsolute(vUp * (fWant - fNow));
    Thrown th = { penE->en_ulID, fWant, _pTimer->CurrentTick() };
    _athrown.push_back(th);
    _ctLaunched++;
    _ulRose = penE->en_ulID;
    _fRoseFrom = penE->GetPlacement().pl_PositionVector % vUp;
    _fRose = 0.0f;
    _tmRoseUntil = gametime::After(_pTimer->CurrentTick(), 3.0f);
    _strLaunched.PrintF("%s (%u) thrown up at %.1f u/s (%.1f m/s)", penE->GetClass()->ec_pdecDLLClass->dec_strName,
      penE->en_ulID, fWant / u, fWant);
    US_LOG(SB_TAG " shockwave: %s\n", _strLaunched.str_String);
  }
  // (past its size: it fades, its colliders off)
  if (_wave.fRadius > 12.0f) _wave.bOn = FALSE;
};

static BOOL SlamHits(CEntity *pen, const FLOAT3D &vUp, FLOAT fDown) {
  const FLOAT u = _settings.fUnit;
  const FLOAT3D v0 = pen->GetPlacement().pl_PositionVector, v1 = v0 - vUp * (3.0f * u + fDown);
  const FLOAT fR = 1.25f * u;
  BOOL bLived = FALSE;
  // (a magnet stuck in the world under him: broken by it - Nailgun.h)
  nailgun::SlamMagnets(v0, v1, fR);
  FOREACHINDYNAMICCONTAINER(pen->GetWorld()->wo_cenEntities, CEntity, iten) {
    CEntity *penE = iten;
    if (penE == pen || !(penE->GetFlags() & ENF_ALIVE) || !UsEnemy(penE)) continue;
    BOOL bSeen = FALSE;
    for (size_t i = 0; i < _aulSlamHit.size(); i++) bSeen |= _aulSlamHit[i] == penE->en_ulID;
    if (bSeen) continue;
    FLOATaabbox3D box;
    penE->GetBoundingBox(box);
    // (the segment's point nearest the box's middle, then the box's point nearest that)
    const FLOAT3D vD = v1 - v0, vC = box.Center();
    const FLOAT fT = Clamp(((vC - v0) % vD) / Max(vD % vD, 0.0001f), 0.0f, 1.0f);
    const FLOAT3D vOn = v0 + vD * fT;
    FLOAT3D vNear;
    for (INDEX k = 1; k <= 3; k++) vNear(k) = Clamp(vOn(k), box.Min()(k), box.Max()(k));
    if ((vNear - vOn).Length() > fR) continue;
    // (a wall between: no)
    CCastRay cr(pen, v0 + vUp * u, vC);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
    cr.cr_bPhysical = TRUE;
    raygrid::Cast(pen->GetWorld(), cr);
    if (cr.cr_penHit != NULL) continue;
    _aulSlamHit.push_back(penE->en_ulID);
    const ULONG ulID = penE->en_ulID;
    const FLOAT fBefore = ((CLiveEntity *)penE)->en_fHealth, fDamage = 2.0f * weapons::us_fDamageScale;
    hitlog::From from("slam");
    knockback::Next kb(50000.0f, 0, -vUp);
    pen->InflictDirectDamage(penE, pen, DMT_IMPACT, fDamage, vNear, -vUp);
    CEntity *penAfter = physics::FindEntity(ulID);
    const BOOL bAlive = penAfter != NULL && (penAfter->GetFlags() & ENF_ALIVE);
    bLived |= bAlive;
    _ctSlamHits++;
    _strSlamHit.PrintF("hit %s (%u), damage %.1f (ULTRAKILL's 2), health %.1f -> %.1f", penE->GetClass()->ec_pdecDLLClass->dec_strName,
      ulID, fDamage, fBefore, bAlive ? ((CLiveEntity *)penAfter)->en_fHealth : 0.0f);
    US_LOG(SB_TAG " slam: %s\n", _strSlamHit.str_String);
  }
  return bLived;
};

// How far down the floor is (m) under the middle of the feet - the slam's lowest height (P4); a big number: none near.
static FLOAT FloorBelow(CEntity *pen, const FLOAT3D &vUp) {
  const FLOAT fFar = 20.0f;
  const FLOAT3D vFrom = pen->GetPlacement().pl_PositionVector + vUp * 0.05f;
  CCastRay cr(pen, vFrom, vFrom - vUp * fFar);
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
  cr.cr_bPhysical = TRUE;
  raygrid::Cast(pen->GetWorld(), cr);
  return cr.cr_penHit != NULL ? Max(cr.cr_fHitDistance - 0.05f, 0.0f) : 1e6f;
};

// The rules (movement::Rules): every tick, right before the engine moves him.
static RideHook _pfRide = NULL;

// A slam over and nothing of it kept (a rocket mounted - Grenade.PlayerRideStart: heavyFall off; a launch -
// NewMovement.Launch: heavyFall off, fallSpeed 0): no slam storage, no slam jump's window, no fall to land from.
static void EndSlam(void) {
  _ukMem.bSlamming = FALSE;
  _ukMem.bSlamStorage = FALSE;
  _ukMem.bStillHolding = FALSE;
  _ukMem.fSlamForce = 0.0f;
  _ukMem.fSuperJump = _ukMem.fExtraJump = 0.0f;
  _ukMem.fEnemyBounce = 0.0f;
  _ukMem.fFallSpeed = 0.0f;
  _mem.bSlamming = FALSE;
  _mem.fSlamFall = 0.0f;
};
static BOOL _bRideJumpWas = FALSE;
void SetRideHook(RideHook pfHook) { _pfRide = pfHook; };
static FloorHook _pfFloor = NULL;
void SetFloorHook(FloorHook pfHook) { _pfFloor = pfHook; };

static void HeavyOn(CEntity *pen);

// --- Numbers that are numbers (Finite.h). A tester in the Sacred Yards' water (2026-11-28): his velocity for a moment not a
// number, then his place - only the level's background seen ("thrown to the world's edge"), our HUD and gun gone. The
// engine's numbers for him, as the rules take them this tick: a velocity that isn't one - none (he stands still); faster
// than the engine lets anything go - its own limit (PreMoving clamps each axis to 300 m/s itself, right after us); the
// gravity's way, pull or top speed not a number or wild (over 1000 g) - the last good ones, his own fields too (the core
// pulls him by them after the rules). A velocity out of the rules that isn't one - none. Each time written down: the log,
// the guard's file - what the engine had then.
static const FLOAT ENGINE_TOP_SPEED = 300.0f;   // m/s on each axis (MovableEntity.es PreMoving: fMaxSpeed)
static const FLOAT GRAVITY_WILD = 1e4f;         // m/s2
static FLOAT3D _vUpGood(0, 1, 0);
static FLOAT _fGravityGood = 30.0f, _fGravityVGood = 70.0f;
static ULONG _ctWild = 0;
static CTString _strWild = "none";

static BOOL WildGravity(FLOAT f) { return !finite::Is(f) || f < 0.0f || f > GRAVITY_WILD; };

static void Wild(CEntity *pen, const char *strWhat, const FLOAT3D &vWas) {
  _ctWild++;
  const CMovableEntity *pm = (const CMovableEntity *)pen;
  const FLOAT3D &vAt = pen->GetPlacement().pl_PositionVector;
  _strWild.PrintF("%s (%g %g %g) at %.2f: he's at %g %g %g, his contents %d (feet) %d (head), immersion %.3f; the "
    "engine's gravity %g (top %g) along %g %g %g, field %g (top %g) along %g %g %g; velocity %g %g %g", strWhat, vWas(1),
    vWas(2), vWas(3), _pTimer->CurrentTick(), vAt(1), vAt(2), vAt(3), pm->en_iDnContent, pm->en_iUpContent,
    pm->en_fImmersionFactor, pm->en_fGravityA, pm->en_fGravityV, pm->en_vGravityDir(1), pm->en_vGravityDir(2),
    pm->en_vGravityDir(3), pm->en_fForceA, pm->en_fForceV, pm->en_vForceDir(1), pm->en_vForceDir(2), pm->en_vForceDir(3),
    pm->en_vCurrentTranslationAbsolute(1), pm->en_vCurrentTranslationAbsolute(2), pm->en_vCurrentTranslationAbsolute(3));
  if (_ctWild <= 20) US_LOG(SB_TAG " move: numbers gone wild - %s\n", _strWild.str_String);
  strazh::Note(CTString("numbers gone wild (put right): ") + _strWild);
};

static void KeepNumbers(CEntity *pen, movement::State &st) {
  CMovableEntity *pm = (CMovableEntity *)pen;
  // (his own fields: the core's pull after the rules - its gravity, its swimming - reads them)
  if (!finite::Is(pm->en_vGravityDir) || Abs(pm->en_vGravityDir.Length() - 1.0f) > 0.1f) {
    Wild(pen, "the gravity's way", pm->en_vGravityDir);
    pm->en_vGravityDir = -_vUpGood;
  }
  if (WildGravity(pm->en_fGravityA)) {
    Wild(pen, "the gravity's pull", FLOAT3D(pm->en_fGravityA, 0, 0));
    pm->en_fGravityA = _fGravityGood;
  }
  if (WildGravity(pm->en_fGravityV)) {
    Wild(pen, "the gravity's top speed", FLOAT3D(pm->en_fGravityV, 0, 0));
    pm->en_fGravityV = _fGravityVGood;
  }
  if (!finite::Is(pm->en_vCurrentTranslationAbsolute)) {
    Wild(pen, "his velocity (the engine's)", pm->en_vCurrentTranslationAbsolute);
    pm->en_vCurrentTranslationAbsolute = FLOAT3D(0, 0, 0);
  }
  _vUpGood = -pm->en_vGravityDir;
  _fGravityGood = pm->en_fGravityA;
  _fGravityVGood = pm->en_fGravityV;
  // (the state the rules read)
  if (!finite::Is(st.vUp) || Abs(st.vUp.Length() - 1.0f) > 0.1f) st.vUp = _vUpGood;
  if (WildGravity(st.fGravity)) st.fGravity = _fGravityGood;
  if (!finite::Is(st.vNormal)) st.vNormal = st.vUp;
  if (!finite::Is(st.vVelocity)) {
    Wild(pen, "his velocity", st.vVelocity);
    st.vVelocity = FLOAT3D(0, 0, 0);
  }
  // (V1 never goes that fast by the rules: only the engine's forces can - written down too)
  if (Abs(st.vVelocity(1)) > ENGINE_TOP_SPEED || Abs(st.vVelocity(2)) > ENGINE_TOP_SPEED ||
    Abs(st.vVelocity(3)) > ENGINE_TOP_SPEED) {
    Wild(pen, "his velocity past the engine's limit", st.vVelocity);
    for (INDEX i = 1; i <= 3; i++) st.vVelocity(i) = Clamp(st.vVelocity(i), -ENGINE_TOP_SPEED, ENGINE_TOP_SPEED);
  }
};

// What V1 stands on goes - a platform, a raft, a lift: he goes with it, turns with it, and leaves with none of its speed.
// ULTRAKILL's PlayerMovementParenting: while its GroundCheck touches a thing that moves, the thing's move is added to his
// place each physics step and its yaw to the camera's, nothing to his velocity. The engine carries whoever has a reference by
// pulling him to its speed with his own acceleration - and the rules leave him none: a platform going sideways slid out from
// under him; a real touch of its edge threw him the other way at its speed (the core counts on the carry it doesn't get) -
// found 2026-12-03, Palenque's and the Ziggurat's platforms, the raft over the lava. So: the engine's reference let go, the
// brush's own move this tick (its PreMoving's: the pushers come first) into his. m a tick; zero for what's at rest
static FLOAT3D FloorMove(CMovableEntity *pm, CEntity *penFloor, FLOAT &aTurn) {
  aTurn = 0.0f;
  if (penFloor == NULL || !(penFloor->en_ulPhysicsFlags & EPF_MOVABLE)) return FLOAT3D(0, 0, 0);
  CMovableEntity *penOn = (CMovableEntity *)penFloor;
  if ((penOn->en_ulPhysicsFlags & EPF_ONBLOCK_MASK) != EPF_ONBLOCK_PUSH || !penOn->en_lnInMovers.IsLinked()) return FLOAT3D(0, 0, 0);
  const FLOATmatrix3D &mTurn = penOn->en_mIntendedRotation;
  const FLOAT3D vRadius = pm->GetPlacement().pl_PositionVector - penOn->GetPlacement().pl_PositionVector;
  const FLOAT3D vDelta = penOn->en_vIntendedTranslation + vRadius * mTurn - vRadius;
  // (its heading's turn: where its turn takes straight ahead)
  const FLOAT3D vAhead = FLOAT3D(0, 0, -1) * mTurn;
  if (Abs(vAhead(1)) > 1e-5f) aTurn = ATan2(-vAhead(1), -vAhead(3));
  // (ULTRAKILL lets go of what jumps 2 u or turns 5 degrees in one of its steps of 0.008 s: a teleport, not a ride)
  const FLOAT fSteps = _pTimer->TickQuantum / 0.008f;
  if (vDelta.Length() > 2.0f * _settings.fUnit * fSteps || Abs(aTurn) > 5.0f * fSteps) {
    aTurn = 0.0f;
    return FLOAT3D(0, 0, 0);
  }
  return vDelta;
};

// A lift, a plate that sinks, a spike trap, a bouncer answer to a touch - and a touch is the engine's own, of a move stopped by
// them. V1 goes right along a floor and comes down on it by its reach, stopped by nothing: he stood on a bouncer like on any floor
// (Sam's thrown), on a lift that waited for him (only a hard landing touched - found 2026-12-03). So, a brush of its own newly under
// him (each polygon of it once, as Sam touches each he steps on): 2 cm into it this tick - the engine stops him there and does the
// rest. The level's own brushes answer nothing: left alone
static void TouchFloor(CEntity *penFloor, const FLOAT3D &vUp, FLOAT3D &vMove) {
  const TIME tmNow = _pTimer->CurrentTick();
  const BOOL bSame = _pbpoFoundFloor == _pbpoTouched && tmNow - _tmOnTouched < _pTimer->TickQuantum * 1.5f;
  _pbpoTouched = _pbpoFoundFloor;
  _tmOnTouched = tmNow;
  if (bSame || IsOfClass(penFloor, "WorldBase")) return;
  _fTouchDown = 0.02f / _pTimer->TickQuantum;
  _tmTouch = tmNow;
  vMove -= vUp * _fTouchDown;
  _ctTouches++;
};

static BOOL RulesTimed(CEntity *pen, const movement::State &st, movement::Result &res);
// (timed: inside Sam's physics, his PreMoving - not in our tick hook; the guard's "ours" a tick with it)
static BOOL Rules(CEntity *pen, const movement::State &stEngine, movement::Result &res) {
  perf::Scope s(perf::MOVE_HOOK);
  perf::TickScope ts(perf::TS_MOVE);
  movement::State st = stEngine;
  // (the last tick's touch of a floor, TouchFloor: the push into it stopped there - not the world's doing)
  if (_fTouchDown != 0.0f) {
    if (_pTimer->CurrentTick() - _tmTouch < _pTimer->TickQuantum * 1.5f) st.vVelocity -= st.vUp * _fTouchDown;
    _fTouchDown = 0.0f;
  }
  KeepNumbers(pen, st);
  const BOOL bOurs = RulesTimed(pen, st, res);
  // (out of the rules: a velocity that isn't one - none)
  if (bOurs && (!finite::Is(res.vMove) || !finite::Is(res.vEnd))) {
    Wild(pen, "the rules' velocity", res.vMove);
    res.vMove = res.vEnd = FLOAT3D(0, 0, 0);
  }
  return bOurs;
};

static BOOL RulesTimed(CEntity *pen, const movement::State &st, movement::Result &res) {
  // (the preset as the console has it: us_bUkPreset, kept between runs)
  if ((us_bUkPreset != 0) != _bUk) SetUk(us_bUkPreset != 0);
  StepUp(pen);
  // (ULTRAKILL's water: the engine's floating out of his movement this tick - NoSwim gives his density back after it)
  if (_bUk && us_bMove) HeavyOn(pen);
  if (!us_bMove) {
    feel::Reset(pen);
    // (traced too: tests compare with Sam's own movement)
    const CMovableEntity *pmen = (CMovableEntity *)pen;
    Trace(pen, pmen->en_vCurrentTranslationAbsolute, pmen->en_penReference.ep_pen != NULL, FALSE);
    return FALSE;
  }
  // Sam's jump sound ("Sounds\Player\Jump.wav") plays the tick after his jump mark (en_tmJumped, Player.es) is set: with
  // ULTRAKILL's jump sound there the core doesn't set it - anything else that did is counted (the owner hears Sam's
  // "huh" as a jump starts, 2026-10-18)
  {
    const FLOAT tmMark = ((CMovableEntity *)pen)->en_tmJumped;
    if (tmMark != _tmJumpMark && tmMark > _pTimer->CurrentTick() - _pTimer->TickQuantum * 1.5f && !_bMarkOurs) {
      _ctForeignMarks++;
      US_LOG(SB_TAG " Sam's jump mark set by something else at %.2f (tick %.2f)\n", tmMark, _pTimer->CurrentTick());
    }
    _tmJumpMark = tmMark;
  }
  // the rules' sub-steps in this tick (D-017): each with its share of the tick, the velocity carried from one to the next
  const INDEX ctSteps = Clamp(_settings.iSubsteps, (INDEX)1, (INDEX)32);
  rules::Input in;
  in.tmTick = _pTimer->TickQuantum / ctSteps;
  in.vVelocity = st.vVelocity + _vPush;
  _vPush = FLOAT3D(0, 0, 0);
  const BOOL bLaunched = _bLaunch;
  if (_bLaunch) {
    in.vVelocity = _vLaunch;
    _bLaunch = FALSE;
    // (NewMovement.Launch: the slam over; boost = false - the dash over and its invulnerability with it (Move puts him
    // back on layer 2), a slide's boost too while the slide goes on: ULTRAKILL's freeslide - the launch's velocity kept
    // whole, walking's air control, still "sliding" (no stamina back, the slide jump, let go or stuck to end it). The core
    // thrown under him in a slide - its ~70 u/s and 35. Its boostLeft is left as it was, unused: here 0 - a later slide
    // isn't invulnerable on it either. The owner, 2026-12-01 (D-074); jumping 0.5 s, the jump's cooldown 0.2 s; a rocket
    // jump's wind)
    EndSlam();
    _ukMem.bBoost = FALSE;
    _ukMem.fBoostLeft = 0.0f;
    _ukMem.fJumpingLeft = Max(_ukMem.fJumpingLeft, 0.5f);
    _ukMem.fJumpCooldown = Max(_ukMem.fJumpCooldown, 0.2f);
    if (_fLaunchWind >= 0.0f) _ukMem.fWind = Max(_ukMem.fWind, _fLaunchWind);
  }
  // (the Whiplash's: its velocity this tick; pulling him - off the ground, the pull's velocity all through it)
  const BOOL bPulled = _bPulledNext;
  FLOAT3D vPulled(0, 0, 0);
  if (_bSetVel) {
    in.vVelocity = _vSetVel;
    vPulled = _vSetVel;
    _bSetVel = FALSE;
  }
  _bPulledNext = FALSE;
  in.bPulled = _bUk && bPulled;
  in.vUp = st.vUp;
  in.fLevelGravity = st.fGravity;
  in.bGround = st.bGround;
  if (bLaunched || bPulled) in.bGround = FALSE;
  in.vNormal = st.vNormal;
  // (not while going up: a jump's first tick is still within reach. Nor as he's launched: NewMovement.Launch has him
  // jumping, the ground not holding him - here the floor in reach put him back on it the same tick, standing still (Sam's
  // own flag off under the rules), and the ground's velocity along it dropped the launch's up: a Jackhammer's jump off the
  // floor and a rocket jump from standing went nowhere, only from the air - the owner, 2026-11-20: "once in 10 hits")
  _bReached = FALSE;
  FLOAT fGap = 0.0f;
  // (what he's on, for the effects and the slide's sound: the engine's own reference, else the floor in reach - V1 is moved
  // right along a floor, never into it, so the engine has none for him on a flat one, walking, sliding or standing:
  // en_pbpoStandOn was asked before 2026-12-03, and a slide over grass or sand had the generic sparks and no layer)
  INDEX iFloorSurface = st.bGround ? ((CMovableEntity *)pen)->en_iReferenceSurface : -1;
  const CBrushPolygon *pbpoFloor = st.bGround ? ((CMovableEntity *)pen)->en_pbpoStandOn : NULL;
  CEntity *penFloor = st.bGround ? ((CMovableEntity *)pen)->en_penReference.ep_pen : NULL;
  if (!st.bGround && !bPulled && !bLaunched && (st.vVelocity % st.vUp) <= 0.5f) {
    FLOAT3D vFloor;
    if (FindFloor(pen, st.vUp, vFloor, fGap)) {
      in.bGround = TRUE;
      in.vNormal = vFloor;
      _bReached = TRUE;
      iFloorSurface = _iFoundSurface;
      pbpoFloor = _pbpoFoundFloor;
      penFloor = _penFoundFloor;
    }
    // (a floor of ours - nearer than Sam's, or his none)
    FLOAT3D vOurs;
    FLOAT fOurs = 0.0f;
    if (_pfFloor != NULL && _pfFloor(pen, _settings.fGroundReach * _settings.fUnit, vOurs, fOurs) &&
      (!_bReached || fOurs < fGap)) {
      in.bGround = TRUE;
      in.vNormal = vOurs;
      fGap = fOurs;
      _bReached = TRUE;
      iFloorSurface = -1;
      pbpoFloor = NULL;
      penFloor = NULL;
    }
  }
  // (a floor that hurts whoever's on it - Sam's Lava surface: 2 every half a second. The engine asks it of who has a reference
  // alone - TestSurfaceDamage, in PreMoving -, and V1 has none on a flat floor: he stood on the Land of the Damned's lava for
  // nothing, where Sam loses some 4 a second - 2026-12-03)
  if (us_bFloorHurts && !st.bGround && iFloorSurface >= 0) {
    CWorld *pwo = pen->GetWorld();
    if (iFloorSurface < pwo->wo_astSurfaceTypes.Count()) ((CMovableEntity *)pen)->TestSurfaceDamage(pwo->wo_astSurfaceTypes[iFloorSurface]);
  }
  // (V1 has no walk key: any key pressed is the full speed - and Sam's walk key, Shift by default, doesn't halve it)
  in.vWish = movement::Wish(pen, st, st.keys.fForward, st.keys.fSide, 0.5f);
  if (in.vWish.Length() > 0.01f) in.vWish.SafeNormalize(); else in.vWish = FLOAT3D(0, 0, 0);
  in.vForward = movement::Wish(pen, st, 1.0f, 0.0f, 0.5f);
  in.vForward.SafeNormalize();
  in.vRight = movement::Wish(pen, st, 0.0f, 1.0f, 0.5f);
  in.vRight.SafeNormalize();
  in.fSide = Clamp(st.keys.fSide * 2.0f, -1.0f, 1.0f); // (Sam's walk key halves it: V1 has none)
  in.bJump = st.keys.bJump;
  const BOOL bJumpKeySeen = keys::Seen(keys::KEY_JUMP);
  in.vWallNormal = FLOAT3D(0, 0, 0);
  in.bWall = FindWall(pen, st.vUp, in.vWallNormal);
  in.fFloorBelow = in.bGround ? 0.0f : FloorBelow(pen, st.vUp);
  // (the uk rules': the wall along the keys, standing on the floor itself, an enemy to jump off in the air)
  in.bWallAhead = _bUk && in.bWall && WallAhead(pen, st.vUp, in.vWish);
  in.bStand = st.bGround;
  in.bDucked = st.bDucked;
  // (ULTRAKILL's stamina on Harmless and Lenient: 2 and 1.5 times as fast back)
  {
    const INDEX iDiff = damage::Difficulty();
    in.fStaminaMul = iDiff == 0 ? 2.0f : iDiff == 1 ? 1.5f : 1.0f;
  }
  // (on the ground as the rules have it: Sam's own flag is off standing still under them)
  in.bFrictionless = _bUk && in.bGround && gasoline::Underfoot(pen->GetPlacement().pl_PositionVector, st.vUp);
  in.bWaterUnder = _bUk && WaterUnder(pen);
  in.bInWater = _bUk && InWater(pen);
  _bInWater = in.bInWater;
  _bFrictionless = in.bFrictionless;
  _iSamState = player::PropIndex(pen, player::PROP_STATE, -1);
  { const FLOAT *pf = (const FLOAT *)player::Prop(pen, player::PROP_FALLTIME); _fSamFall = pf != NULL ? *pf : -1.0f; }
  _bDucked = st.bDucked;
  in.bEnemyNear = _bUk && !in.bGround && EnemyNear(pen, st.vUp);
  // (the slam into enemies: the last tick's slam, swept on as far as this tick takes it)
  if (_bUk && _bSlamming) {
    in.bSlamEnemy = SlamHits(pen, st.vUp, 100.0f * _settings.fUnit * _pTimer->TickQuantum);   // (its slam: 100 u/s)
  } else {
    _aulSlamHit.clear();
    in.bSlamEnemy = FALSE;
  }
  const FLOAT fFloorAtStart = in.fFloorBelow;
  // (the debug line: the presses' times - the keys of this tick came between the last tick and this one)
  const FLOAT tmBase = _pTimer->CurrentTick() - _pTimer->TickQuantum;
  {
    const FLOAT fCtrl = keys::PressedAt(keys::KEY_SLIDE), fSpace = keys::PressedAt(keys::KEY_JUMP);
    if (fCtrl >= 0.0f) _tmCtrl = tmBase + fCtrl * _pTimer->TickQuantum;
    if (fSpace >= 0.0f) _tmSpace = tmBase + fSpace * _pTimer->TickQuantum;
  }
  const FLOAT fSpeedBefore = _fSpeed;
  // a ride (Rockets.h): its keys this tick; on it - the rules run keyless, his move the ride's; jumped off - a jump as
  // from the ground (ULTRAKILL's Jump() from the ride); left - from standing still in the air
  INDEX iRide = RIDE_NONE;
  FLOAT3D vRide(0, 0, 0);
  if (_pfRide != NULL) {
    const BOOL bJumpPress = keys::PressedAt(keys::KEY_JUMP) >= 0.0f || (st.keys.bJump && !_bRideJumpWas);
    const BOOL bSlidePress = keys::PressedAt(keys::KEY_SLIDE) >= 0.0f;
    iRide = _pfRide(pen, st.keys.fForward, in.fSide, bJumpPress, bSlidePress, vRide);
  }
  _bRideJumpWas = st.keys.bJump;
  const BOOL bRiding = iRide == RIDE_ON;
  // (on it, or off it this tick: no slam kept - the owner, 2026-10-20: slammed onto a rocket, its slam went on
  // building under the ride, and the jump off it - "on the ground" to the rules - was a slam's jump: into the sky)
  if (iRide != RIDE_NONE) EndSlam();
  if (iRide == RIDE_JUMPED) {
    in.bGround = TRUE;
    in.vNormal = st.vUp;
    in.vVelocity = FLOAT3D(0, 0, 0);
  } else if (iRide == RIDE_LEFT) {
    in.vVelocity = FLOAT3D(0, 0, 0);
  }

  rules::Output out, all;
  memset(&out, 0, sizeof(out));
  memset(&all, 0, sizeof(all));
  FLOAT3D vMove(0, 0, 0);
  for (INDEX i = 0; i < ctSteps; i++) {
    // V1's keys as they were by this sub-step's end (pressed mid-tick: from the sub-step it came in); the test hooks
    // hold theirs for the whole tick
    const FLOAT fAt = (i + 1.0f) / ctSteps;
    in.bDash = _bDashKey || keys::HeldAt(keys::KEY_DASH, fAt);
    in.bSlide = _bSlideKey || keys::HeldAt(keys::KEY_SLIDE, fAt);
    // the jump: Sam's key read with its time in the tick when it was down this tick (Super Slide Jump's window is
    // 3 x 8 ms); else his action's (tests, or the jump rebound in his controls) from the tick's start
    in.bJump = bJumpKeySeen ? keys::HeldAt(keys::KEY_JUMP, fAt) : st.keys.bJump;
    if (bRiding) in.bDash = in.bSlide = in.bJump = FALSE;
    if (_bUk) ukrules::Step(ukrules::UK, in, _ukMem, out);
    else rules::Step(_settings, in, _mem, out);
    vMove += out.vMove;
    in.vVelocity = out.vEnd;
    // (the floor comes nearer as he falls through the tick)
    in.fFloorBelow = Max(in.fFloorBelow + (out.vMove % in.vUp) * in.tmTick, 0.0f);
    // off the ground by a jump or a dash off it: the air for the rest of the tick (landing is the engine's, at the tick)
    if (out.bJumped || out.bLifted) in.bGround = FALSE;
    all.bJumped |= out.bJumped;
    all.bLifted |= out.bLifted;
    all.bDashStarted |= out.bDashStarted;
    all.bDashRefused |= out.bDashRefused;
    all.bSlideJumped |= out.bSlideJumped;
    all.bSlamLanded |= out.bSlamLanded;
    all.bSlamBounced |= out.bSlamBounced;
    all.bDashing |= out.bDashing;
    all.bWallJumped |= out.bWallJumped;
    all.bClinging |= out.bClinging;
    all.bSlamStoredNow |= out.bSlamStoredNow;
    all.bDashJumped |= out.bDashJumped;
    all.bDashStored |= out.bDashStored;
    all.bDashExtended |= out.bDashExtended;
    if (out.bSuperSlideJumped) {
      all.bSuperSlideJumped = TRUE;
      all.fSsjBonus = out.fSsjBonus;
    }
    all.bInvulnerable |= out.bInvulnerable;
    all.bAirSlid |= out.bAirSlid;
    all.bSlamStarted |= out.bSlamStarted;
    if (out.bDove) {
      all.bDove = TRUE;
      all.iDives = out.iDives;
      all.fDiveFrom = out.fDiveFrom;
    }
    if (out.iSlamExit != 0) all.iSlamExit = out.iSlamExit;
    all.bShockwave |= out.bShockwave;
    all.bEnemyStepped |= out.bEnemyStepped;
    all.bSlamEnemyBounced |= out.bSlamEnemyBounced;
    all.bSkimmed |= out.bSkimmed;
    if (out.fLandFall > 0.0f) all.fLandFall = out.fLandFall;
  }
  if (all.bSkimmed) {
    _ctSkims++;
    US_LOG(SB_TAG " move: skimmed off water\n");
  }
  // (through enemies while sliding or slamming - ULTRAKILL's)
  ThroughEnemies(pen, _bUk && (_ukMem.bSliding || _ukMem.bSlamming));
  // (launched - an explosion: off the ground, as a jump would take him)
  if (bLaunched) all.bLifted = TRUE;
  // (off a rocket by a jump: how fast up - a slam kept would show here: the owner's sky)
  if (iRide == RIDE_JUMPED) {
    US_LOG(SB_TAG " move: jumped off a ride: %.1f u/s up\n", (out.vEnd % st.vUp) / _settings.fUnit);
  }
  keys::EndTick();

  res.vMove = vMove / (FLOAT)ctSteps;
  res.vEnd = out.vEnd;
  // on the ground by the GroundCheck's reach: down onto it this tick (else, his fall stopped by the rules, he'd hang over
  // the floor that gap, sinking by the core's gravity alone - found 2026-10-18 by slidejump)
  if (_bReached && !all.bJumped && !all.bLifted) res.vMove -= st.vUp * (fGap / _pTimer->TickQuantum);
  // (a brush of its own newly under him: a real touch. One the engine has him on is touched already)
  if (st.bGround) {
    _pbpoTouched = ((CMovableEntity *)pen)->en_pbpoStandOn;
    _tmOnTouched = _pTimer->CurrentTick();
  } else if (us_bFloorTouch && _bReached && penFloor != NULL && !all.bJumped && !all.bLifted && !bPulled && !bRiding) {
    TouchFloor(penFloor, st.vUp, res.vMove);
  }
  // (and with the floor, if it goes: FloorMove. Not off it by a jump, a dash's lift or a launch this tick, nor pulled)
  if (us_bFloorCarries && penFloor != NULL && in.bGround && !all.bJumped && !all.bLifted && !bPulled && !bRiding) {
    CMovableEntity *pm = (CMovableEntity *)pen;
    FLOAT aTurn;
    const FLOAT3D vDelta = FloorMove(pm, penFloor, aTurn);
    if (vDelta.ManhattanNorm() > 1e-5f || aTurn != 0.0f) {
      res.vMove += vDelta / _pTimer->TickQuantum;
      pm->en_aDesiredRotationRelative(1) += aTurn / _pTimer->TickQuantum;   // (set anew each tick by Player.es)
      if (pm->en_penReference.ep_pen != NULL) {
        // (the floor that hurts: the engine won't ask it now)
        if (us_bFloorHurts && st.bGround && iFloorSurface >= 0 && iFloorSurface < pen->GetWorld()->wo_astSurfaceTypes.Count()) {
          pm->TestSurfaceDamage(pen->GetWorld()->wo_astSurfaceTypes[iFloorSurface]);
        }
        pm->en_penReference = NULL;
        pm->en_vReferencePlane = FLOAT3D(0, 0, 0);
        pm->en_pbpoStandOn = NULL;
      }
      _ctCarried++;
    }
  }
  // (on a rocket: where it takes him, off the ground - and his own velocity none, as ULTRAKILL's rider's (its rb.velocity
  // zeroed each step, his place set over it): the rocket blown up under him, its explosion meets him still, where he rode
  // - 2 u over its tail, 1 u ahead - and throws him up. Ours kept the rocket's velocity his: he flew on away from it,
  // its sphere behind him - the tester's flying rocket shot under him, no hurt and no boost (the owner, 2026-11-28: "the
  // rocket worked before" - its explosion was at its nose then, ahead of him, till the rocket jump of 26.11 put it at its
  // tail, as there))
  _vRideVelocity = bRiding ? vRide : FLOAT3D(0, 0, 0);
  if (bRiding) {
    res.vMove = vRide;
    res.vEnd = us_bRideStill ? FLOAT3D(0, 0, 0) : vRide;
    out.vEnd = res.vEnd;
    all.bLifted = TRUE;
    all.bJumped = FALSE;
  }
  // (pulled by the Whiplash - not dashing: straight at its speed the whole tick, HookArm.FixedUpdate's velocity; a slam
  // begun in it is stored and goes the pull's way)
  if (bPulled && !(_ukMem.bBoost && !_ukMem.bSliding) && !all.bJumped) {
    res.vMove = vPulled;
    res.vEnd = vPulled;
    out.vEnd = vPulled;
    all.bLifted = TRUE;
  }
  // (with ULTRAKILL's jump sound there, Sam's own isn't played: off the ground "otherwise")
  const BOOL bOurJumpSound = feel::Has(feel::SND_JUMP);
  res.bJumped = all.bJumped && !bOurJumpSound;
  res.bLifted = all.bLifted || (all.bJumped && bOurJumpSound);
  // (the core sets the mark after this, for res.bJumped: ours - seen as changed next tick)
  _bMarkOurs = res.bJumped;
  // (ULTRAKILL's slide is 1.25 u tall: Sam's crouching box would be it, but under the rules the engine has Sam
  // falling all along - his own state machine never crouches; STATUS: to do)
  res.bHoldCrouch = FALSE;
  // (what happened anywhere in the tick, for the counters; the state as at its end)
  out.bJumped = all.bJumped;
  out.bDashStarted = all.bDashStarted;
  out.bDashRefused = all.bDashRefused;
  out.bSlideJumped = all.bSlideJumped;
  out.bSlamLanded = all.bSlamLanded;
  out.bSlamBounced = all.bSlamBounced;
  out.bDashing = all.bDashing;
  out.bWallJumped = all.bWallJumped;
  out.bClinging = all.bClinging;
  out.bSlamStoredNow = all.bSlamStoredNow;
  out.bDashJumped = all.bDashJumped;
  out.bDashStored = all.bDashStored;
  out.bDashExtended = all.bDashExtended;
  out.bSuperSlideJumped = all.bSuperSlideJumped;
  out.fSsjBonus = all.fSsjBonus;
  _bInvulnerable = all.bInvulnerable;
  if (out.bDashJumped) _ctDashJumps++;
  if (all.bAirSlid) _ctAirSlides++;
  if (all.bDove) {
    _ctDives++;
    _fLastDiveSpeed = _mem.fSlideSpeed;
  }
  if (all.iSlamExit > 0 && all.iSlamExit < 4) _actSlamExits[all.iSlamExit]++;
  if (out.bDashStored) _ctDashStored++;
  if (out.bDashExtended) _ctDashExtended++;
  if (out.bSuperSlideJumped) {
    _ctSsj++;
    _fLastSsjBonus = out.fSsjBonus;
    US_LOG(SB_TAG " super slide jump: +%.3f u/s\n", out.fSsjBonus);
  }
  _bWall = in.bWall;

  _ctTicks++;
  if (out.bJumped) _ctJumps++;
  if (out.bDashStarted) _ctDashes++;
  if (out.bDashRefused) _ctRefused++;
  if (out.bSliding && !_bSliding) _ctSlides++;
  if (out.bSlideJumped) _ctSlideJumps++;
  if (out.bSlamming && !_bSlamming) _ctSlams++;
  if (out.bSlamBounced) _ctBounces++;
  if (out.bWallJumped) _ctWallJumps++;
  if (out.bSlamStoredNow) {
    _ctStored++;
    US_LOG(SB_TAG " slam stored by a wall jump (fell %.2f u so far)\n", out.fSlamFall);
  }
  _bSlamStored = out.bSlamStored;
  _bClinging = out.bClinging;
  _iWallJumpsLeft = out.iWallJumpsLeft;
  if (out.bSlamLanded) {
    _fLastSlamFall = out.fSlamFall;
    US_LOG(SB_TAG " slam landed: fell %.2f u\n", out.fSlamFall);
  }
  // the debug line (P4): what the rules made of the keys, the times from the landing
  {
    const FLOAT tmNow = tmBase;
    if (out.bGround && !_bGround) _tmLanded = tmNow;
    const BOOL bGroundSliding = out.bGround && out.bSliding;
    if (bGroundSliding && !_bWasGroundSliding) _tmSlideBegan = tmNow;
    _bWasGroundSliding = bGroundSliding;
    const FLOAT u = _settings.fUnit;
    CTString strWhat = "";
    const FLOAT fUpNow = (out.vEnd % st.vUp) / u;
    if (_bUk) {
      // (the uk rules: no dives of their own - a slide takes the speed carried in)
      if (out.bSuperSlideJumped) {
        strWhat.PrintF("super slide jump (+%.2f): %.2f -> %.2f u/s", out.fSsjBonus, fSpeedBefore, out.fSpeed);
      } else if (all.bEnemyStepped) {
        strWhat.PrintF("jump off an enemy: %.2f u/s up, %.2f along", fUpNow, out.fSpeed);
      } else if (out.bSlamBounced) {
        strWhat.PrintF("slam bounce (force %.2f%s): %.1f u/s up", _ukMem.fSlamForce, all.iSlamExit == 1 ? ", first window" : "",
          fUpNow);
      } else if (out.bSlideJumped) {
        strWhat.PrintF("slide jump: %.2f -> %.2f u/s, %.1f up", fSpeedBefore, out.fSpeed, fUpNow);
      } else if (out.bDashJumped) {
        strWhat.PrintF("dash jump: %.2f u/s", out.fSpeed);
      } else if (out.bJumped) {
        strWhat.PrintF("jump: %.2f -> %.2f u/s", fSpeedBefore, out.fSpeed);
      } else if (all.bSlamStarted) {
        strWhat.PrintF("SLAM: Ctrl %.2f u over the floor (none under 1.76 u)", fFloorAtStart / u);
      } else if (all.bAirSlid) {
        strWhat.PrintF("slide in the air: Ctrl %.2f u over the floor (within 0.76 u)", fFloorAtStart / u);
      } else if (out.bSliding && !_bSliding) {
        strWhat.PrintF("slide: %.2f u/s (carried in x%.2f)", out.fSpeed, Max(_ukMem.fCarry, 1.0f));
      }
    } else if (all.bDove) {
      strWhat.PrintF("DIVE x%d (+%.1f): %.2f -> %.2f u/s", all.iDives, _mem.fSlideSpeed - all.fDiveFrom, all.fDiveFrom,
        out.fSpeed);
    } else if (out.bSuperSlideJumped) {
      strWhat.PrintF("super slide jump (+%.2f): %.2f -> %.2f u/s", out.fSsjBonus, fSpeedBefore, out.fSpeed);
    } else if (out.bSlamBounced) {
      strWhat.PrintF("slam bounce (exit %d) to %.2f u: %.2f -> %.2f u/s", all.iSlamExit, _mem.fBounceHeight,
        fSpeedBefore, out.fSpeed);
    } else if (out.bSlideJumped) {
      strWhat.PrintF("slide jump, no dive (Space %.2f s after the slide began; the window %.2f s): %.2f -> %.2f u/s",
        _tmSpace - _tmSlideBegan, _settings.fDiveWindow, fSpeedBefore, out.fSpeed);
    } else if (out.bDashJumped) {
      strWhat.PrintF("dash jump: %.2f u/s", out.fSpeed);
    } else if (out.bJumped) {
      strWhat.PrintF("jump, no slide (Space before Ctrl, or no Ctrl): %.2f -> %.2f u/s", fSpeedBefore, out.fSpeed);
    } else if (all.iSlamExit == 2) {
      strWhat.PrintF("slam landed into a slide (%s): %.2f u/s", _mem.bSlamStoredExit ? "stored" : "plain", out.fSpeed);
    } else if (all.bSlamStarted) {
      strWhat.PrintF("SLAM: Ctrl %.2f u over the floor (none under %.2f u)", fFloorAtStart / u, _settings.fSlamMinHeight);
    } else if (all.bAirSlid) {
      strWhat.PrintF("air slide, not a slam: Ctrl %.2f u over the floor, %.2f s after the jump", fFloorAtStart / u,
        _mem.fSinceJump);
    }
    if (strWhat != "") {
      // (a jump: the keys' times from the landing and from each other; in the air: what Ctrl made)
      if (out.bJumped) {
        _strDebug.PrintF("Ctrl %+.2f s, Space %+.2f s from the landing, Ctrl->Space %.2f s | %s", _tmCtrl - _tmLanded,
          _tmSpace - _tmLanded, _tmSpace - _tmCtrl, strWhat.str_String);
      } else {
        _strDebug = strWhat;
      }
      if (all.bDove || out.bSlideJumped || out.bSlamBounced || all.bSlamStarted || all.bAirSlid || all.iSlamExit == 2) US_LOG(SB_TAG " move: %s\n", _strDebug.str_String);
    }
  }
  // the sounds and the camera (Feel.h)
  feel::Events ev;
  ev.bJumped = out.bJumped;
  ev.bBounced = out.bSlamBounced;
  ev.bWallJumped = out.bWallJumped;
  ev.bLastWallJump = out.bWallJumped && out.iWallJumpsLeft == 0;
  ev.bDashed = out.bDashStarted;
  ev.bDashRefused = out.bDashRefused;
  ev.bSlamLanded = out.bSlamLanded;
  ev.bLanded = st.fLanding > 2.0f;   // m/s down as he landed (a step down isn't a landing)
  ev.bSliding = out.bSliding;
  ev.bClinging = out.bClinging;
  ev.bGround = out.bGround;
  ev.bDashing = out.bDashing;
  ev.bSlamStoredNow = out.bSlamStoredNow;
  ev.bSlamStored = out.bSlamStored;
  ev.bDashJumped = out.bDashJumped;
  ev.bSuperSlideJumped = out.bSuperSlideJumped;
  ev.fSlamFall = out.fSlamFall;
  ev.vVelocity = out.vEnd;
  ev.vUp = st.vUp;
  ev.fSide = in.fSide;
  ev.fDashSide = out.bDashing ? Clamp((_bUk ? _ukMem.vHeading : _mem.vDashDir) % in.vRight, -1.0f, 1.0f) : 0.0f;
  ev.fLanding = st.fLanding / _settings.fUnit;
  ev.bShockwave = all.bShockwave;
  ev.bSuperBounce = out.bSlamBounced && all.iSlamExit == 1;
  ev.fWind = out.fWind;
  ev.bBoost = out.bBoost;
  ev.iHeadingView = out.iHeadingView;
  ev.bWalking = out.bWalking;
  ev.fLandFall = all.fLandFall;
  ev.iWallJumpsDone = _bUk ? _ukMem.iWallJumps : 0;
  ev.bDucked = st.bDucked;
  ev.bSlamming = out.bSlamming;
  ev.iWallSurface = in.bWall ? _iWallSurface : -1;
  ev.iFloorSurface = iFloorSurface;
  ev.pbpoFloor = pbpoFloor;
  ev.pbpoWall = in.bWall ? _pbpoWall : NULL;
  ev.vWallHit = _vWallHit;
  ev.vWallNormal = in.vWallNormal;
  if (all.bShockwave && _bUk) StartWave(pen, st.vUp, Max(_ukMem.fSlamForce, 1.0f));
  StepWave(pen);
  KeepThrown(pen);
  WatchRise(pen);
  if (all.bEnemyStepped) _ctEnemySteps++;
  // (off an enemy the slam hit: its LandingImpact - the landing's sound and shake)
  if (all.bSlamEnemyBounced) {
    _ctSlamBounces++;
    feel::Play(feel::SND_LAND);
    feel::ShakeUk(0.5f);
  }
  feel::OnTick(pen, ev);
  feel::ApplyView(pen);
  _bDashing = out.bDashing;
  _bSliding = out.bSliding;
  _bSlamming = out.bSlamming;
  _fStamina = out.fStamina;
  _bGround = out.bGround;
  _vVelocity = out.vEnd;
  _bWalking = out.bWalking;
  _fSpeed = out.fSpeed;
  _fTopSpeed = Max(_fTopSpeed, _fSpeed);
  Trace(pen, out.vEnd, out.bGround, out.bJumped);
  return TRUE;
};

// --- ULTRAKILL's water (the uk preset walks him in it - SetUk's TakeWater): Sam's swimming kept off him. Player.es asks
// for its swimming box (SWIMSMALL, then SWIM) every tick it finds him in water - its swim and dive states, their low view;
// in it he hung 0.7 m off the bottom, our ground never met, his jump cut off as his head came out (2026-11-04). Refused
// while ours has the water - his state, box and view stay a standing man's; one already in it (a save's, the preset's
// change in water) put back on his feet after the tick.
static const INDEX BOX_STAND = 0, BOX_SWIM = 2, BOX_SWIMSMALL = 3;   // (Models\Player\SeriousSam\Player.h)
typedef BOOL (CMovableModelEntity::*CChangeBoxNow)(INDEX);
static CChangeBoxNow _pChangeBoxNow = NULL;
static BOOL _bBoxHooked = FALSE;
static ULONG _ctSwimRefused = 0, _ctSwimUndone = 0;

static BOOL OursInWater(CEntity *pen) { return _bUk && us_bMove && pen == movement::Tracked() && movement::Active(); };

class CBoxHook : public CMovableModelEntity {
public:
  BOOL P_ChangeBoxNow(INDEX iBox) {
    if ((iBox == BOX_SWIM || iBox == BOX_SWIMSMALL) && OursInWater(this)) {
      _ctSwimRefused++;
      return FALSE;
    }
    return (this->*_pChangeBoxNow)(iBox);
  };
};

// (and the engine's own floating kept out of his movement: heavy as a stone while it moves him. Sam's density is the
// water's or half of it (Player.es: 500 while he'd dive), so the engine's PreMoving swings between its swimming branch and
// gravity scaled by how immersed he is - this tick's, while SeriousBridge's take-back has last tick's contents; heavy,
// the buoyancy is 0.99 in water and out, its plain branch, taken back as on land. Without it, 2026-11-04 in
// 1_4_Teotihuacan's 4 m channel: a fall from its top 0.80 s (ULTRAKILL's rule ~1.02, heavy 1.00), the jump off its bottom
// 8.5 m (heavy 10.4). His own density again after the tick - none of it in a save)
static const FLOAT HEAVY_DENSITY = 1e5f;
static FLOAT _fSamDensity = -1.0f;
static ULONG _ulHeavyOf = 0;

static void HeavyOn(CEntity *pen) {
  CMovableEntity *pmen = (CMovableEntity *)pen;
  if (_fSamDensity < 0.0f || _ulHeavyOf != pen->en_ulID) {
    _fSamDensity = pmen->en_fDensity;
    _ulHeavyOf = pen->en_ulID;
  }
  pmen->en_fDensity = HEAVY_DENSITY;
};

static void HeavyOff(CEntity *pen) {
  if (_fSamDensity < 0.0f || pen == NULL || pen->en_ulID != _ulHeavyOf) return;
  ((CMovableEntity *)pen)->en_fDensity = _fSamDensity;
  _fSamDensity = -1.0f;
};

void NoSwim(CEntity *pen) {
  HeavyOff(pen);
  if (pen == NULL) return;
  if (!_bBoxHooked || !OursInWater(pen)) return;
  INDEX *piState = (INDEX *)player::Prop(pen, player::PROP_STATE);
  if (piState == NULL || (*piState != player::PST_SWIM && *piState != player::PST_DIVE)) return;
  if (!(((CMovableModelEntity *)pen)->*_pChangeBoxNow)(BOX_STAND)) return;
  *piState = player::PST_STAND;
  ((CPlayerEntity *)pen)->en_plViewpoint.pl_PositionVector(2) = _pShell->GetFLOAT("plr_fViewHeightStand");
  _ctSwimUndone++;
};

BOOL Init(void) {
  memset(&_mem, 0, sizeof(_mem));
  memset(&_ukMem, 0, sizeof(_ukMem));
  _pChangeBoxNow = &CMovableModelEntity::ChangeCollisionBoxIndexNow;
  HFuncPatch hPatch = CreatePatch(_pChangeBoxNow, &CBoxHook::P_ChangeBoxNow,
    "UltraSam: CMovableModelEntity::ChangeCollisionBoxIndexNow()");
  _bBoxHooked = hPatch != NULL && hPatch->IsPatched();
  if (!_bBoxHooked) CPrintF(SB_TAG " (the collision box's change unpatched: Sam swims in water after all)\n");
  return movement::Init(&Rules);
};

void Release(BOOL bWorldGone) {
  feel::Reset(bWorldGone ? NULL : movement::Tracked());
  if (!bWorldGone) HeavyOff(movement::Tracked());
  _fSamDensity = -1.0f;
  movement::TakeWater(_bUk);
  movement::Release();
  memset(&_mem, 0, sizeof(_mem));
  memset(&_ukMem, 0, sizeof(_ukMem));
  _bDashing = FALSE;
  _bSliding = FALSE;
  _bSlamming = FALSE;
  _bSlamStored = FALSE;
  _bDashKey = FALSE;
  _bSlideKey = FALSE;
};

FLOAT Speed(void) { return _fSpeed; };
BOOL Ground(void) { return _bGround; };
BOOL Dashing(void) { return _bDashing; };
BOOL Invulnerable(void) { return _bInvulnerable; };
BOOL DashComing(void) {
  if (!_bUk || !us_bMove || !_ukMem.bStarted) return FALSE;
  const BOOL bKey = _bDashKey || keys::HeldAt(keys::KEY_DASH, 1.0f);
  return bKey && !_ukMem.bOldDash && !_ukMem.bSlow && _ukMem.fStamina >= ukrules::UK.fDashCost;
};
BOOL Sliding(void) { return _bSliding; };
BOOL Ducked(void) { return _bDucked; };
FLOAT JumpingLeft(void) { return _bUk ? _ukMem.fJumpingLeft : -1.0f; };
BOOL Slamming(void) { return _bSlamming; };
FLOAT Stamina(void) { return _fStamina; };
FLOAT3D Velocity(void) { return _vVelocity; };
FLOAT3D PlayerVelocity(BOOL bTrue) {
  FLOAT3D v = _vVelocity;
  if (!bTrue && Dashing() && !Sliding()) v /= 3.0f;
  return v + _vRideVelocity;
};
void Push(const FLOAT3D &vAdd) { _vPush += vAdd; };
void Launch(const FLOAT3D &vVelocity, FLOAT fWind) {
  _bLaunch = TRUE;
  _vLaunch = vVelocity;
  _fLaunchWind = fWind;
  _vPush = FLOAT3D(0, 0, 0);
  _tmLaunched = _pTimer->CurrentTick();
};
FLOAT LaunchedAgo(void) { return _pTimer->CurrentTick() - _tmLaunched; };

void SetVelocity(const FLOAT3D &vVelocity, BOOL bPulled) {
  _bSetVel = TRUE;
  _vSetVel = vVelocity;
  _bPulledNext = bPulled;
};
ULONG EnemySteps(void) { return _ctEnemySteps; };
BOOL Walking(void) { return _bWalking; };

CTString DebugLine(void) { return _strDebug; };

// --- the test bot (TestDives): a person's presses, frame by frame
static INDEX _iBotDives = 0, _iBotDone = 0;
static FLOAT _fBotBefore = 0.05f, _fBotGap = 0.05f;
static BOOL _bBotHold = FALSE;   // the slide key held all along (no fresh press: no dive after the first)
enum BotState { BOT_OFF, BOT_START, BOT_AIR, BOT_GROUND, BOT_SLAMUP, BOT_SLAMDOWN, BOT_SLAMLAND };
static BOOL _bBotHeld = FALSE;   // the slams' bot: the slide key held from the top to the bounce
static BotState _eBot = BOT_OFF;
static DOUBLE _tmBotSince = 0.0;   // the state's start (the game's lerped time - gametime::Drawn)
static BOOL _bBotJumped = FALSE;

static void BotKeys(BOOL bSlide, BOOL bJump) {
  keys::SetVirtual(keys::KEY_SLIDE, bSlide);
  keys::SetVirtual(keys::KEY_JUMP, bJump);
};

void TestDives(const char *strArgs) {
  char strHold[16] = "";
  if (strcmp(strArgs, "off") == 0 || sscanf(strArgs, "%d %f %f %15s", &_iBotDives, &_fBotBefore, &_fBotGap, strHold) < 1) {
    _eBot = BOT_OFF;
    BotKeys(FALSE, FALSE);
    US_LOG(SB_TAG " dive bot: off\n");
    return;
  }
  _bBotHold = strcmp(strHold, "hold") == 0;
  _iBotDone = 0;
  _eBot = BOT_START;
  _tmBotSince = gametime::Drawn();
  US_LOG(SB_TAG " dive bot: %d dives, the slide key %.3f s before each landing, the jump %.3f s after it\n", _iBotDives,
    _fBotBefore, _fBotGap);
};

// the scheduled presses (TestPress): a key, down and up (the game's lerped time)
struct Press {
  keys::Key k;
  DOUBLE tmDown, tmUp;   // (as drawn - gametime::Drawn)
};
static Press _apr[8];
static INDEX _ctPresses = 0;

void TestPress(const char *strArgs) {
  // (what the last list still holds let go - an empty one after a slide left its key down for whatever ran next in the open
  // game: seven checks failed by it on 2026-12-03, and a video before them)
  if (_ctPresses > 0) BotKeys(FALSE, FALSE);
  _ctPresses = 0;
  const DOUBLE tm = gametime::Drawn();
  const char *pch = strArgs;
  char strKey[16];
  FLOAT fDown, fUp;
  INDEX iRead = 0;
  while (_ctPresses < (INDEX)ARRAYCOUNT(_apr) && sscanf(pch, "%15s %f %f%n", strKey, &fDown, &fUp, &iRead) == 3) {
    Press &pr = _apr[_ctPresses++];
    pr.k = strcmp(strKey, "jump") == 0 ? keys::KEY_JUMP : keys::KEY_SLIDE;
    pr.tmDown = tm + fDown;
    pr.tmUp = tm + fUp;
    pch += iRead;
  }
  US_LOG(SB_TAG " test presses: %d\n", _ctPresses);
};

void TestSlams(const char *strArgs) {
  _iBotDives = 3;
  _fBotGap = 0.03f;
  sscanf(strArgs, "%d %f", &_iBotDives, &_fBotGap);
  _iBotDone = 0;
  _eBot = BOT_SLAMUP;
  _tmBotSince = gametime::Drawn();
  BotKeys(FALSE, TRUE);
  US_LOG(SB_TAG " slam bot: %d slams in place, Ctrl held from the top through the landing, the jump %.3f s after it\n",
    _iBotDives, _fBotGap);
};

void BotFrame(void) {
  if (_ctPresses > 0) {
    const DOUBLE tm = gametime::Drawn();
    BOOL abDown[keys::KEY_COUNT] = { FALSE, FALSE, FALSE };
    BOOL bLeft = FALSE;
    for (INDEX i = 0; i < _ctPresses; i++) {
      if (tm >= _apr[i].tmDown && tm < _apr[i].tmUp) abDown[_apr[i].k] = TRUE;
      if (tm < _apr[i].tmUp) bLeft = TRUE;
    }
    keys::SetVirtual(keys::KEY_SLIDE, abDown[keys::KEY_SLIDE]);
    keys::SetVirtual(keys::KEY_JUMP, abDown[keys::KEY_JUMP]);
    if (!bLeft) _ctPresses = 0;
    return;
  }
  if (_eBot == BOT_OFF) return;
  CEntity *pen = movement::Tracked();
  if (pen == NULL) return;
  const DOUBLE tm = gametime::Drawn();
  const FLOAT tmIn = (FLOAT)(tm - _tmBotSince);
  const FLOAT3D vUp = -((CMovableEntity *)pen)->en_vGravityDir;
  switch (_eBot) {
    case BOT_START:
      // from the ground: the slide key, the jump <gap> later
      BotKeys(TRUE, tmIn >= _fBotGap && tmIn < _fBotGap + 0.1f);
      if (tmIn >= _fBotGap + 0.1f) {
        _iBotDone++;
        _eBot = BOT_AIR;
        _tmBotSince = tm;
      }
      break;
    case BOT_AIR: {
      // in the air: the slide key let go, pressed again <before> s before he lands (the fall's speed and the floor)
      const FLOAT fDown = -(((CMovableEntity *)pen)->en_vCurrentTranslationAbsolute % vUp);
      const FLOAT fFloor = FloorBelow(pen, vUp);
      const BOOL bSoon = tmIn > 0.15f && fDown > 0.5f && fFloor / fDown <= _fBotBefore;
      BotKeys(_bBotHold || bSoon || (tmIn > 0.15f && Ground()), FALSE);
      if (tmIn > 0.15f && Ground()) {
        if (_iBotDone >= _iBotDives) {
          _eBot = BOT_OFF;
          BotKeys(FALSE, FALSE);
          US_LOG(SB_TAG " dive bot: done, %d dives pressed\n", _iBotDone);
          return;
        }
        _eBot = BOT_GROUND;
        _tmBotSince = tm;
      }
      } break;
    case BOT_SLAMUP: {
      // up (the first jump, or a bounce): the slide key at the top
      const FLOAT fUp = ((CMovableEntity *)pen)->en_vCurrentTranslationAbsolute % vUp;
      BotKeys(FALSE, tmIn < 0.1f);
      if (tmIn > 0.2f && fUp <= 0.0f) {
        _eBot = BOT_SLAMDOWN;
        _tmBotSince = tm;
      }
      } break;
    case BOT_SLAMDOWN:
      // slamming, the slide key held through the landing
      BotKeys(TRUE, FALSE);
      if (Ground()) {
        _eBot = BOT_SLAMLAND;
        _tmBotSince = tm;
      }
      break;
    case BOT_SLAMLAND:
      // landed: the jump <gap> after, Ctrl still held; then up again
      BotKeys(TRUE, tmIn >= _fBotGap && tmIn < _fBotGap + 0.1f);
      if (tmIn >= _fBotGap + 0.1f) {
        if (++_iBotDone >= _iBotDives) {
          _eBot = BOT_OFF;
          BotKeys(FALSE, FALSE);
          US_LOG(SB_TAG " slam bot: done, %d slams\n", _iBotDone);
          return;
        }
        _eBot = BOT_SLAMUP;
        _tmBotSince = tm - 0.1f;   // (the bounce's jump is pressed already)
      }
      break;
    case BOT_GROUND:
      // landed: the jump <gap> after it, the slide key held
      BotKeys(TRUE, tmIn >= _fBotGap && tmIn < _fBotGap + 0.1f);
      if (tmIn >= _fBotGap + 0.1f) {
        _iBotDone++;
        _eBot = BOT_AIR;
        _tmBotSince = tm;
      }
      break;
  }
};

CTString Status(void) {
  CTString str;
  str.PrintF("%s, preset %s (%u enemy steps, %s, Sam's step up %.2f m, ours %.2f m); %s; speed %.2f u/s (top %.2f), %s, %u jumps, %u dashes (%u refused), %u slides (%u slide jumps), %u slams (%u bounces, last fell %.2f u), %u stored, %u dash jumps, %u dash storages, %u dash extensions, %u super slide jumps (last +%.3f u/s), %u air slides, %u dives (last %.2f u/s), slam exits %u up %u along %u diagonal, %u wall jumps, %u Sam jump marks, stamina %.2f; walk %.1f u/s, jump %.2f u, gravity %s, dash %.1f u/s %.2f s, %d substeps, 1 u = %.4f m",
    us_bMove ? "V1 movement" : "Sam's movement (us_bMove 0)", _bUk ? "uk" : "ours", _ctEnemySteps, CTString(0, "Sam's state %d, fall time %.2f", _iSamState, _fSamFall).str_String, _fSamStepUp, _bUk ? 2.1f * _settings.fUnit : _fSamStepUp, movement::Status().str_String, _fSpeed, _fTopSpeed,
    _bGround ? "on the ground" : "in the air", _ctJumps, _ctDashes, _ctRefused, _ctSlides, _ctSlideJumps, _ctSlams, _ctBounces,
    _fLastSlamFall, _ctStored, _ctDashJumps, _ctDashStored, _ctDashExtended, _ctSsj, _fLastSsjBonus, _ctAirSlides, _ctDives, _fLastDiveSpeed, _actSlamExits[1], _actSlamExits[2], _actSlamExits[3], _ctWallJumps, _ctForeignMarks, _fStamina, _settings.fWalkSpeed,
    _settings.fJumpHeight, _settings.fGravity > 0.0f ? CTString(0, "%.1f u/s2", _settings.fGravity).str_String : "the level's",
    _settings.fDashSpeed, _settings.fDashTime, _settings.iSubsteps, _settings.fUnit);
  str += CTString(0, "; the slam into enemies: %u hits, %u bounces off them; last: %s", _ctSlamHits, _ctSlamBounces,
    _strSlamHit.str_String);
  str += CTString(0, "; the shockwave: %u let out, %u enemies thrown up; last: %s, rose %.2f m", _ctWaves, _ctLaunched,
    _strLaunched.str_String, _fRose);
  str += CTString(0, "; %u slides/slams through enemies (now %s), %u skims off water, %s floor", _ctThrough,
    _bThrough ? CTString(0, "through, in %s, sliding %d slamming %d", _strInEnemy.str_String, _ukMem.bSliding, _ukMem.bSlamming).str_String : "solid", _ctSkims, _bFrictionless ? "frictionless" : "normal");
  str += CTString(0, "; a floor that goes took him %u ticks, %u floors touched", _ctCarried, _ctTouches);
  str += _bInWater ? ", in water" : ", dry";
  str += CTString(0, " (Sam's swimming %s: %u asked and refused, %u undone)",
    _bBoxHooked ? "kept off" : "UNPATCHED", _ctSwimRefused, _ctSwimUndone);
  str += CTString(0, "; numbers gone wild and put right %u times (last: %s)", _ctWild, _strWild.str_String);
  CEntity *penBox = player::Local();
  str += CTString(0, "; his box tests models: %s (%u times given back as a save left it)", penBox == NULL ? "-" :
    (penBox->GetCollisionFlags() & ECF_TEST_MODELS) ? "yes" : "no", _ctThroughRestored);
  return str;
};

}; // namespace
