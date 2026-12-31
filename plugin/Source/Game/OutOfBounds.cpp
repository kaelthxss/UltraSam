/* UltraSam - out of the map brought back, as ULTRAKILL's OutOfBounds. See OutOfBounds.h. */
#include "StdH.h"
#include "GameTime.h"
#include "OutOfBounds.h"
#include "LevelStats.h"
#include "Rockets.h"
#include "UsMove.h"
#include "SBridge.h"
#include "Player.h"
#include "Sweep.h"
#include "ShadowsAhead.h"
#include "Finite.h"
#include "Strazh.h"
#include <Extras/XGizmo/Objects/StructPtr.h>

namespace oob {

INDEX us_iOobMode = 1;
FLOAT us_fOobGrace = 0.5f;
FLOAT us_fOobBack = 1.0f;

// CPlayer's centre message (Player.es 41, 42): Sam prints it himself, low in the middle, till its end
static const ULONG PROP_CENTER_MESSAGE = (401UL << 8) | 41;
static const ULONG PROP_CENTER_MESSAGE_END = (401UL << 8) | 42;
static const char *MESSAGE = "Whoops, sorry about that.";   // ULTRAKILL's (OutOfBounds: its HUD message)
static const FLOAT MESSAGE_TIME = 3.0f;
// the safe ground's history: a spot each 0.25 s, the last 4 s - a return goes to one stood on a while before he left
// (the last ticks before a clip may be under the floor already: a sector's box still holds him there)
static const INDEX SPOTS = 16;
static const FLOAT SPOT_EVERY = 0.25f;
static const FLOAT REPEAT_TIME = 3.0f;   // s: out again this soon after a return - an older spot (its ground was bad)

struct Spot { FLOAT3D vAt; FLOAT tm; };
static Spot _aSpots[SPOTS];
static INDEX _ctSpots = 0, _iSpotNext = 0;
static BOOL _bHaveFirst = FALSE;
static Spot _spFirst;             // the level's first safe ground: the last resort
static FLOAT _tmInLast = -1.0f;   // the last tick in a sector
static FLOAT _tmOut = 0.0f;       // s out of every sector now
static FLOAT _tmReturned = -100.0f;
static FLOAT _tmPicked = 0.0f;    // the spot the last return went to: its time
static ULONG _ctReturns = 0;
static ULONG _ctNotNumber = 0;    // (returns for a place that wasn't a number - Finite.h)
static FLOAT _tmOutAll = 0.0f;
static CTString _strLast;

void Reset(void) {
  _ctSpots = _iSpotNext = 0;
  _bHaveFirst = FALSE;
  _tmInLast = -1.0f;
  _tmOut = 0.0f;
  _tmReturned = -100.0f;
  _tmPicked = 0.0f;
};

INDEX Sectors(CEntity *pen) {
  INDEX ct = 0;
  {FOREACHSRCOFDST(pen->en_rdSectors, CBrushSector, bsc_rsEntities, pbsc)
    ct++;
  ENDFOR}
  return ct;
};

// stands on the world's own still brushes (a moving one - a lift - would carry the spot away; a model - an enemy, a
// crate - may go): on the ground (V1's rules hold him there themselves - the engine's reference stays empty) and a ray
// down from his feet meets the world's base
static BOOL OnStillGround(CEntity *pen) {
  CMovableEntity *pm = (CMovableEntity *)pen;
  if (pm->en_penReference == NULL && !(usmove::us_bMove && usmove::Ground())) return FALSE;
  const FLOAT3D &vDown = pm->en_vGravityDir;
  const FLOAT3D vFrom = pen->GetPlacement().pl_PositionVector - vDown * 0.5f;
  CCastRay cr(pen, vFrom, vFrom + vDown * 1.5f);
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  pen->GetWorld()->CastRay(cr);
  return cr.cr_penHit != NULL && IsOfClass(cr.cr_penHit, "WorldBase");
};

static void Note(const FLOAT3D &vAt, FLOAT tmNow) {
  if (!_bHaveFirst) {
    _bHaveFirst = TRUE;
    _spFirst.vAt = vAt;
    _spFirst.tm = tmNow;
  }
  if (_ctSpots > 0 && tmNow - _aSpots[(_iSpotNext + SPOTS - 1) % SPOTS].tm < SPOT_EVERY) return;
  _aSpots[_iSpotNext].vAt = vAt;
  _aSpots[_iSpotNext].tm = tmNow;
  _iSpotNext = (_iSpotNext + 1) % SPOTS;
  if (_ctSpots < SPOTS) _ctSpots++;
};

// the newest spot stood on at least us_fOobBack before he left the sectors - older than the last return's, if he's out
// again soon after it; none: the oldest kept, else the level's first
static BOOL Pick(FLOAT tmNow, Spot &sp) {
  const BOOL bRepeat = tmNow - _tmReturned < REPEAT_TIME;
  BOOL bFound = FALSE;
  for (INDEX i = 0; i < _ctSpots; i++) {
    const Spot &s = _aSpots[(_iSpotNext + SPOTS - 1 - i) % SPOTS];
    if (s.tm > _tmInLast - us_fOobBack) continue;
    if (bRepeat && s.tm >= _tmPicked) continue;
    sp = s;
    bFound = TRUE;
    break;
  }
  if (!bFound && _ctSpots > 0 && !bRepeat) {
    sp = _aSpots[(_iSpotNext + SPOTS - _ctSpots) % SPOTS];
    bFound = TRUE;
  }
  if (!bFound && _bHaveFirst) {
    sp = _spFirst;
    bFound = TRUE;
  }
  return bFound;
};

static void BringBack(CEntity *pen, FLOAT tmNow) {
  Spot sp;
  if (!Pick(tmNow, sp)) return;
  rockets::EndRide();
  // (ULTRAKILL's: the position only - where he looks kept; his velocity zeroed)
  CPlacement3D pl = pen->GetPlacement();
  pl.pl_PositionVector = sp.vAt;
  if (!finite::Is(FLOAT3D(pl.pl_OrientationAngle(1), pl.pl_OrientationAngle(2), pl.pl_OrientationAngle(3)))) {
    pl.pl_OrientationAngle = ANGLE3D(0, 0, 0);
  }
  pen->Teleport(pl, FALSE);
  ((CMovableEntity *)pen)->en_vCurrentTranslationAbsolute = FLOAT3D(0, 0, 0);
  usmove::SetVelocity(FLOAT3D(0, 0, 0), FALSE);
  CTString *pstr = (CTString *)player::Prop(pen, PROP_CENTER_MESSAGE);
  FLOAT *ptm = (FLOAT *)player::Prop(pen, PROP_CENTER_MESSAGE_END);
  if (pstr != NULL && ptm != NULL) {
    *pstr = MESSAGE;
    *ptm = gametime::After(tmNow, MESSAGE_TIME);
  }
  _ctReturns++;
  levelstats::OnOutOfMap(TRUE, 0.0f);
  _strLast = CTString(0, "back to %.2f %.2f %.2f (stood on %.2f s before he left) after %.2f s out", sp.vAt(1), sp.vAt(2),
    sp.vAt(3), _tmInLast - sp.tm, _tmOut);
  US_LOG(SB_TAG " out of the map: %s\n", _strLast.str_String);
  _tmReturned = tmNow;
  _tmPicked = sp.tm;
  _tmOut = 0.0f;
};

// --- His move's end (the engine's DoMoving): a place that isn't a number undone at once (Finite.h). Our robot found the
// tester's fling, 2026-11-27: dashing into the Sacred Yards' pool and out of it at its south side, the engine's own move
// (its collisions - our velocity a number all through) left his place "not a number", 6 times in 56 tries. Put back where
// he was before the move, standing still: no frame drawn from nowhere (OnStep's check stays behind it). Each time written
// down - the log, the guard's file - with the move that did it.
typedef void (CMovableEntity::*CDoMoving)(void);
static CDoMoving _pDoMoving = NULL;
static BOOL _bMoveHooked = FALSE;
static CEntity *_penWatched = NULL;   // (the player, as OnStep last saw him)
static ULONG _ulWatched = 0;
static ULONG _ctMovesUndone = 0;
static CTString _strMoveUndone = "none";

static void MoveUndone(CMovableEntity *pm, const CPlacement3D &plBefore, const FLOAT3D &vIntended,
  const FLOAT3D &vVelocity, CEntity *penStoodOn) {
  _ctMovesUndone++;
  _strMoveUndone.PrintF("at %.2f: from %g %g %g, the move %g %g %g a tick (velocity %g %g %g), on %s, contents %d (feet) "
    "%d (head), immersion %.3f", _pTimer->CurrentTick(), plBefore.pl_PositionVector(1), plBefore.pl_PositionVector(2),
    plBefore.pl_PositionVector(3), vIntended(1), vIntended(2), vIntended(3), vVelocity(1), vVelocity(2), vVelocity(3),
    penStoodOn != NULL ? penStoodOn->GetClass()->ec_pdecDLLClass->dec_strName : "nothing (in the air)",
    pm->en_iDnContent, pm->en_iUpContent, pm->en_fImmersionFactor);
  if (_ctMovesUndone <= 20) {
    US_LOG(SB_TAG " out of the map: the engine's move left his place not a number - undone (%s)\n",
      _strMoveUndone.str_String);
  }
  strazh::Note(CTString("the engine's move left his place not a number - undone: ") + _strMoveUndone);
  pm->SetPlacement(plBefore);
  pm->en_vCurrentTranslationAbsolute = FLOAT3D(0, 0, 0);
  usmove::SetVelocity(FLOAT3D(0, 0, 0), FALSE);
};

class CMoveHook : public CMovableEntity {
public:
  void P_DoMoving(void) {
    if (this != _penWatched || en_ulID != _ulWatched) {
      (this->*_pDoMoving)();
      return;
    }
    const CPlacement3D plBefore = GetPlacement();
    const FLOAT3D vIntended = en_vIntendedTranslation;
    const FLOAT3D vVelocity = en_vCurrentTranslationAbsolute;
    CEntity *penStoodOn = en_penReference;
    (this->*_pDoMoving)();
    if (!finite::Is(GetPlacement().pl_PositionVector) && finite::Is(plBefore.pl_PositionVector)) {
      MoveUndone(this, plBefore, vIntended, vVelocity, penStoodOn);
    }
  };
};

// --- The cause (found 2026-11-27): Sam's moving brushes give the engine their sectors' force by GetDefaultForce
// (MovingBrush.es GetForce, WorldBase.es) - which sets only the gravity of the ten fixed forces and never the field. The
// engine's TestFields asks with its own two CForceStrengths on its stack, never cleared (the class has no constructor):
// the field read is whatever was left there. In Sam's 1.07 that happened to be harmless; with these builds of the library
// it can be infinite - the player in a moving brush's sector (the Sacred Yards' pool water, and the air over it inside
// the brush) gets a field of "infinity" along "not a number" (the robot's lines: field 1.#INF, top 7.25e19) - the
// tester's fling, the owner's "known 1.10 bug". (The engine's own CEntity::GetForce, every other brush's, says "no force
// field" itself.) The brushes' function: Classics Patch already patched its code (its gravity multiplier, which leaves the
// field as it found it) - not patched twice: the class's vtable's cell for GetForce (31 in the Second Encounter: Classics
// Patch's VFOFFSET_ENTITY_GETFORCE; checked - the player's cell there leads to the engine's exported CEntity::GetForce)
// made ours, the first world with a moving brush; ours fills in first what the brush leaves unset - no field; the plain
// gravity down (30 m/s2, 70 m/s) for a force past the fixed ones, which it doesn't set either - then goes on to what was
// there (Classics Patch's, the brush's own), which sets over them what it sets. The cell given back as the plugin ends.
typedef void (CEntity::*CGetForce)(INDEX, const FLOAT3D &, CForceStrength &, CForceStrength &);
static CGetForce _pBrushGetForce = NULL;
static BOOL _bForceTried = FALSE, _bForceHooked = FALSE;
static const INDEX FORCE_SLOT = 31;
static size_t *_pForceCell = NULL;     // (the brushes' vtable's cell, while it's ours)
static size_t _pfForceWas = 0;         // (what it held)
static ULONG _ctForceCalls = 0;
static CTString _strForce = "not looked for yet";

// (a call's way on: a cell of the vtable to an import's jump - FF 25 - or a patch's - E9 - and so on)
static BOOL Leads(size_t p, size_t pTo) {
  for (INDEX i = 0; i < 4 && p != 0; i++) {
    if (p == pTo) return TRUE;
    const UBYTE *pb = (const UBYTE *)p;
    if (pb[0] == 0xFF && pb[1] == 0x25) p = **(size_t **)(pb + 2);
    else if (pb[0] == 0xE9) p = p + 5 + *(const LONG *)(pb + 1);
    else break;
  }
  return p == pTo;
};

class CBrushForceHook : public CEntity {
public:
  void P_GetForce(INDEX iForce, const FLOAT3D &vPoint, CForceStrength &fsGravity, CForceStrength &fsField) {
    fsField.fs_vDirection = FLOAT3D(0, -1, 0);
    fsField.fs_fAcceleration = 0.0f;
    fsField.fs_fVelocity = 0.0f;
    fsGravity.fs_vDirection = FLOAT3D(0, -1, 0);
    fsGravity.fs_fAcceleration = 30.0f;
    fsGravity.fs_fVelocity = 70.0f;
    _ctForceCalls++;
    (this->*_pBrushGetForce)(iForce, vPoint, fsGravity, fsField);
  };
};

static void HookBrushForce(CEntity *penPlayer) {
  if (_bForceTried || penPlayer == NULL || penPlayer->GetWorld() == NULL) return;
  CEntity *penBrush = NULL;
  FOREACHINDYNAMICCONTAINER(penPlayer->GetWorld()->wo_cenEntities, CEntity, iten) {
    if (!(iten->GetFlags() & ENF_DELETED) && IsOfClass(iten, "Moving Brush")) {
      penBrush = iten;
      break;
    }
  }
  if (penBrush == NULL) return;   // (a world with none: the next one)
  _bForceTried = TRUE;
  StructPtr ptr(ClassicsCore_GetEngineSymbol("?GetForce@CEntity@@UAEXJABV?$Vector@M$02@@AAVCForceStrength@@1@Z"));
  size_t *pvtPlayer = *(size_t **)penPlayer;
  size_t *pvtBrush = *(size_t **)penBrush;
  if (ptr.iAddress == NULL || !Leads(pvtPlayer[FORCE_SLOT], ptr.iAddress)) {
    _strForce.PrintF("NOT made ours (the cell %d isn't GetForce: the player's leads to %08X)", FORCE_SLOT,
      (ULONG)pvtPlayer[FORCE_SLOT]);
    CPrintF(SB_TAG " (the moving brushes' force: %s)\n", _strForce.str_String);
    return;
  }
  if (Leads(pvtBrush[FORCE_SLOT], ptr.iAddress)) {
    _strForce = "the engine's own (the library's brushes have none of their own)";
    return;
  }
  _pfForceWas = pvtBrush[FORCE_SLOT];
  StructPtr ptrB(_pfForceWas);
  _pBrushGetForce = ptrB(CGetForce());
  typedef void (CBrushForceHook::*COurs)(INDEX, const FLOAT3D &, CForceStrength &, CForceStrength &);
  COurs pfOurs = &CBrushForceHook::P_GetForce;
  DWORD dwWas = 0;
  if (!VirtualProtect(&pvtBrush[FORCE_SLOT], sizeof(size_t), PAGE_READWRITE, &dwWas)) {
    _strForce = "NOT made ours (its vtable not writable)";
    CPrintF(SB_TAG " (the moving brushes' force: %s)\n", _strForce.str_String);
    return;
  }
  pvtBrush[FORCE_SLOT] = *(size_t *)&pfOurs;
  VirtualProtect(&pvtBrush[FORCE_SLOT], sizeof(size_t), dwWas, &dwWas);
  _pForceCell = &pvtBrush[FORCE_SLOT];
  _bForceHooked = TRUE;
  _strForce.PrintF("ours (the vtable's cell %d; it held %08X)", FORCE_SLOT, (ULONG)_pfForceWas);
  US_LOG(SB_TAG " the moving brushes' force: %s\n", _strForce.str_String);
};

void Shutdown(void) {
  if (_pForceCell == NULL) return;
  DWORD dwWas = 0;
  if (VirtualProtect(_pForceCell, sizeof(size_t), PAGE_READWRITE, &dwWas)) {
    *_pForceCell = _pfForceWas;
    VirtualProtect(_pForceCell, sizeof(size_t), dwWas, &dwWas);
  }
  _pForceCell = NULL;
  _bForceHooked = FALSE;
};

void Init(void) {
  StructPtr ptr(ClassicsCore_GetEngineSymbol("?DoMoving@CMovableEntity@@UAEXXZ"));
  if (ptr.iAddress == NULL) {
    CPrintF(SB_TAG " (CMovableEntity::DoMoving isn't in the engine: a move gone wild is caught a tick later)\n");
    return;
  }
  _pDoMoving = ptr(CDoMoving());
  HFuncPatch hPatch = CreatePatch(_pDoMoving, &CMoveHook::P_DoMoving, "UltraSam: CMovableEntity::DoMoving()");
  _bMoveHooked = hPatch != NULL && hPatch->IsPatched();
  if (!_bMoveHooked) CPrintF(SB_TAG " (CMovableEntity::DoMoving not hooked: a move gone wild is caught a tick later)\n");
};

void OnStep(CEntity *pen) {
  if (pen == NULL) return;
  _penWatched = pen;
  _ulWatched = pen->en_ulID;
  HookBrushForce(pen);
  const FLOAT tmNow = _pTimer->CurrentTick();
  // (not his to steer: dead, a level's intro; the cheats that pass walls - the fly's and the ghost's)
  if (!(pen->GetFlags() & ENF_ALIVE) || ((CLiveEntity *)pen)->en_fHealth <= 0.0f
   || player::PropEntity(pen, player::PROP_CAMERA) != NULL || _pShell->GetINDEX("cht_bGhost")
   || _pShell->GetINDEX("cht_bFly")) {
    _tmOut = 0.0f;
    return;
  }
  // his place not a number (Finite.h: the engine's numbers gone wild - a tester's fling in the Sacred Yards' water,
  // 2026-11-28, only the level's background seen till he loaded): no way out of the map worth keeping, no place to play
  // from - back to safe ground at once, in either mode
  if (!finite::Is(pen->GetPlacement().pl_PositionVector)) {
    _ctNotNumber++;
    US_LOG(SB_TAG " out of the map: his place not a number - brought back\n");
    strazh::Note("his place not a number - brought back to safe ground");
    BringBack(pen, tmNow);
    return;
  }
  if (Sectors(pen) > 0) {
    _tmInLast = tmNow;
    _tmOut = 0.0f;
    if (OnStillGround(pen)) Note(pen->GetPlacement().pl_PositionVector, tmNow);
    return;
  }
  _tmOut += _pTimer->TickQuantum;
  _tmOutAll += _pTimer->TickQuantum;
  levelstats::OnOutOfMap(FALSE, _pTimer->TickQuantum);
  if (us_iOobMode == 1 && _tmOut >= us_fOobGrace - 0.001f) BringBack(pen, tmNow);
};

// The view from out of the map (the owner, 2026-11-14: a tester's ~4 fps after one look out in the Valley of the Kings,
// till a checkpoint's load; "even mine lags when I see the map"). Sam's renderer starts from a sector of the viewer's
// holding his eyes; with none it draws every sector of the level, its models and particles too - no portals to cull by,
// brushes without LODs: the Valley 695 -> 132 fps, the City of the Gods 324 -> 75-95 on the owner's PC; his launch up
// the Valley's tomb shaft, 4.9 s out, frames to 42 ms (docs/PERF.md 10). What it leaves behind: Sam's shadow-map
// cache, the whole level's (2400-3700), kept minutes. Restricted: the world not drawn while the eyes are out - black
// under our arms and HUD till he's brought back (us_fOobGrace); ULTRAKILL never shows its levels from outside either.
// Unrestricted: Sam's way, but once the eyes are in again a cache grown out there is let go (his UncacheShadows) - only
// what's seen made again
INDEX us_bOobDark = TRUE;
INDEX us_bOobFlushShadows = TRUE;
static const ULONG FLUSH_GROWN = 300;   // shadow maps made while out: the whole level's (a few seconds' walk - tens)
static CSymbolPtr _symWorld, _symModels, _symParticles, _symGhost, _symFly;
static BOOL _bDark = FALSE;             // Sam's three switches ours now
static INDEX _iWasWorld = 1, _iWasModels = 1, _iWasParticles = 1;
static BOOL _bEyesOut = FALSE;
static ULONG _ctShadowsOut = 0;         // Sam's cached shadow maps as the eyes went out
static ULONG _ctDarkFrames = 0, _ctDarkSpells = 0, _ctDrawnOut = 0, _ctFlushes = 0;
static CTString _strFlush = "none";

static ULONG CachedShadows(void) {
  ULONG ct = 0;
  if (_pGfx == NULL) return 0;
  FOREACHINLIST(CShadowMap, sm_lnInGfx, _pGfx->gl_lhCachedShadows, itsm) ct++;
  return ct;
};

// (as Sam's renderer looks for them: the player's sectors, one holding the eyes as this frame draws them - or, his own
// holding none, any of the world's)
static FLOAT3D _vEyes(0, 0, 0);
static INDEX _iEyesIn = -1;              // the last frame's: 1 his sector, 2 another of the world's, 0 none
static ULONG _ctEyesElsewhere = 0;
INDEX EyesIn(void) { return _iEyesIn; };
static BOOL EyesOut(CEntity *pen) {
  _vEyes = IWorld::GetViewpoint((CPlayerEntity *)pen, TRUE).pl_PositionVector;
  {FOREACHSRCOFDST(pen->en_rdSectors, CBrushSector, bsc_rsEntities, pbsc)
    if (!(pbsc->bsc_ulFlags & BSCF_HIDDEN) && sweep::InSector(pbsc, _vEyes)) {
      _iEyesIn = 1;
      return FALSE;
    }
  ENDFOR}
  if (sweep::InWorld(pen->GetWorld(), _vEyes)) {
    _iEyesIn = 2;
    _ctEyesElsewhere++;
    return FALSE;
  }
  _iEyesIn = 0;
  return TRUE;
};

static void Light(void) {
  if (!_bDark) return;
  _bDark = FALSE;
  _symWorld.GetIndex() = _iWasWorld;
  _symModels.GetIndex() = _iWasModels;
  _symParticles.GetIndex() = _iWasParticles;
};

static void Darken(void) {
  if (_bDark) return;
  if (!_symWorld.Exists()) {
    _symWorld.Find("gfx_bRenderWorld");
    _symModels.Find("gfx_bRenderModels");
    _symParticles.Find("gfx_bRenderParticles");
  }
  if (!_symWorld.Exists() || !_symModels.Exists() || !_symParticles.Exists()) return;
  _iWasWorld = _symWorld.GetIndex();
  _iWasModels = _symModels.GetIndex();
  _iWasParticles = _symParticles.GetIndex();
  _symWorld.GetIndex() = 0;
  _symModels.GetIndex() = 0;
  _symParticles.GetIndex() = 0;
  _bDark = TRUE;
  _ctDarkSpells++;
};

void OnPreDraw(CDrawPort *pdp, BOOL bOn) {
  CEntity *pen = bOn ? player::Local() : NULL;
  BOOL bOut = FALSE;
  if (pen != NULL && pen->GetWorld() != NULL) {
    if (!_symGhost.Exists()) {
      _symGhost.Find("cht_bGhost");
      _symFly.Find("cht_bFly");
    }
    const BOOL bCheat = (_symGhost.Exists() && _symGhost.GetIndex()) || (_symFly.Exists() && _symFly.GetIndex());
    // (his own view, his to steer - as OnStep: not dead, not a level's intro camera, no cheat passing walls)
    if ((pen->GetFlags() & ENF_ALIVE) && ((CLiveEntity *)pen)->en_fHealth > 0.0f && !bCheat
     && player::PropEntity(pen, player::PROP_CAMERA) == NULL) {
      bOut = EyesOut(pen);
    }
  }
  if (bOut && us_iOobMode == 1 && us_bOobDark) {
    Darken();
    if (_bDark) {
      _ctDarkFrames++;
      if (pdp != NULL) {
        pdp->Fill(C_BLACK | CT_OPAQUE);
        pdp->FillZBuffer(ZBUF_BACK);
      }
    }
  } else {
    Light();
    if (bOut) _ctDrawnOut++;
  }
  if (bOut && !_bEyesOut) _ctShadowsOut = CachedShadows();
  // (the level's whole kept made ahead - ShadowsAhead.h: nothing grown to let go of)
  if (!bOut && _bEyesOut && us_bOobFlushShadows && !shadows::Keeping()) {
    const ULONG ctNow = CachedShadows();
    if (ctNow > _ctShadowsOut + FLUSH_GROWN) {
      _pShell->Execute("UncacheShadows();");
      _ctFlushes++;
      _strFlush.PrintF("%u -> %u", ctNow, CachedShadows());
      US_LOG(SB_TAG " out of the map: the eyes in again - Sam's shadow cache let go, %s\n", _strFlush.str_String);
    }
  }
  _bEyesOut = bOut;
};

void ViewReset(void) {
  Light();
  _bEyesOut = FALSE;
};

CTString Status(void) {
  CEntity *pen = player::Local();
  CEntity *penRef = pen != NULL ? ((CMovableEntity *)pen)->en_penReference : NULL;
  return CTString(0, "out of the map: %s, %u returns (%u for a place not a number; the engine's moves to one undone %u "
    "times, %s, last %s; the moving brushes' force %s, asked %u times), %.2f s out in all, %d safe spots (%s; stands on "
    "%s); last: %s; "
    "the eyes out: %u frames dark (%u times%s), %u drawn out, %u shadow caches let go (last %s), %u cached now; the eyes "
    "at %.2f %.2f %.2f in %s (%u frames in a sector not his)",
    us_iOobMode == 1 ? "brought back" : "let be", _ctReturns, _ctNotNumber, _ctMovesUndone,
    _bMoveHooked ? "hooked" : "NOT hooked", _strMoveUndone.str_String, _strForce.str_String, _ctForceCalls, _tmOutAll,
    _ctSpots, _bHaveFirst ? "a first" : "no first",
    penRef != NULL ? penRef->GetClass()->ec_pdecDLLClass->dec_strName : "nothing",
    _strLast == "" ? "none" : _strLast.str_String, _ctDarkFrames, _ctDarkSpells, _bDark ? ", dark now" : "",
    _ctDrawnOut, _ctFlushes, _strFlush.str_String, CachedShadows(), _vEyes(1), _vEyes(2), _vEyes(3),
    _iEyesIn == 1 ? "his sector" : _iEyesIn == 2 ? "another sector" : _iEyesIn == 0 ? "none" : "-", _ctEyesElsewhere);
};

}; // namespace
