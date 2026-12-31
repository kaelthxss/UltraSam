/* UltraSam - Sam's shadow maps made ahead and kept for the level. See ShadowsAhead.h. */
#include "StdH.h"
#include "ShadowsAhead.h"
#include "ShellVar.h"
#include "SBridge.h"
#include <Engine/Brushes/Brush.h>
#include <Engine/Brushes/BrushArchive.h>
#include <Engine/Graphics/ShadowMap.h>
#include <Engine/Graphics/GfxLibrary.h>

namespace shadows {

INDEX us_bShadowsAhead = TRUE;
FLOAT us_fShadowsAheadMs = 2.0f;

typedef void (CGfxLibrary::*CReduceShadows)(void);
static CReduceShadows _pReduceShadows = NULL;
static BOOL _bHooked = FALSE;
static ShellVar<INDEX> _shd_bCacheAll("shd_bCacheAll");

// (the world being made: from its first map in Sam's own order - brush, mip, sector, polygon - the next one's number;
// never a pointer kept from frame to frame: a world's load frees them all)
static BOOL _bDue = FALSE;
static INDEX _iNext = 0;
static ULONG _ctMade = 0, _ctFrames = 0;
static __int64 _llSpent = 0;
static CTString _strLast = "none yet";
static ULONG _ctWorlds = 0;

class CGfxLibraryHook : public CGfxLibrary {
public:
  void P_ReduceShadows(void);
};

// Sam's, as with shd_bCacheAll on: his stats counted, nothing let go (the player's setting back as it was at once)
void CGfxLibraryHook::P_ReduceShadows(void) {
  INDEX *pb = us_bShadowsAhead ? _shd_bCacheAll.Ptr() : NULL;
  if (pb == NULL || *pb) {
    (this->*_pReduceShadows)();
    return;
  }
  *pb = TRUE;
  (this->*_pReduceShadows)();
  *pb = FALSE;
};

void Init(void) {
  _pReduceShadows = &CGfxLibrary::ReduceShadows;
  HFuncPatch hPatch = CreatePatch(_pReduceShadows, &CGfxLibraryHook::P_ReduceShadows,
    "UltraSam: CGfxLibrary::ReduceShadows()");
  _bHooked = hPatch != NULL && hPatch->IsPatched();
  if (!_bHooked) CPrintF(SB_TAG " shadows ahead: couldn't hook CGfxLibrary::ReduceShadows - Sam's own\n");
};

void Reset(void) {
  _bDue = TRUE;
  _iNext = 0;
  _ctMade = _ctFrames = 0;
  _llSpent = 0;
};

BOOL Keeping(void) { return _bHooked && us_bShadowsAhead; };

// Sam's cache: its maps and the memory they hold (his ReduceShadows' count: a flat one - its colour only)
static void Cache(ULONG &ct, double &dMB) {
  ct = 0;
  SLONG sl = 0;
  if (_pGfx != NULL) {
    FOREACHINLIST(CShadowMap, sm_lnInGfx, _pGfx->gl_lhCachedShadows, itsm) {
      ct++;
      if (itsm->sm_pulCachedShadowMap != &itsm->sm_colFlat) sl += itsm->sm_slMemoryUsed;
    }
  }
  dMB = sl / (1024.0 * 1024.0);
};

void OnPreDraw(void) {
  if (!_bDue || !Keeping()) return;
  CWorld *pwo = IWorld::GetWorld();
  if (pwo == NULL || !GetGameAPI()->IsGameOn()) return;
  // (the budget by the counter's ticks: Sam's 24-bit FPU makes seconds coarse hours into a session)
  static LARGE_INTEGER liFreq = { 0 };
  if (liFreq.QuadPart == 0) QueryPerformanceFrequency(&liFreq);
  LARGE_INTEGER liFrom, liNow;
  QueryPerformanceCounter(&liFrom);
  const __int64 llBudget = (__int64)(liFreq.QuadPart * (double)Clamp(us_fShadowsAheadMs, 0.1f, 50.0f) / 1000.0);
  INDEX i = 0;
  BOOL bAll = TRUE;
  {FOREACHINDYNAMICARRAY(pwo->wo_baBrushes.ba_abrBrushes, CBrush3D, itbr) {
    if (itbr->br_penEntity == NULL) continue;
    FOREACHINLIST(CBrushMip, bm_lnInBrush, itbr->br_lhBrushMips, itbm) {
      FOREACHINDYNAMICARRAY(itbm->bm_abscSectors, CBrushSector, itbsc) {
        FOREACHINSTATICARRAY(itbsc->bsc_abpoPolygons, CBrushPolygon, itbpo) {
          CBrushShadowMap &bsm = itbpo->bpo_smShadowMap;
          if (bsm.bsm_lhLayers.IsEmpty()) continue;
          if (i++ < _iNext) continue;
          QueryPerformanceCounter(&liNow);
          if (liNow.QuadPart - liFrom.QuadPart >= llBudget) {
            bAll = FALSE;
            goto spent;
          }
          bsm.CheckLayersUpToDate();
          bsm.Prepare();
          bsm.SetAsCurrent();
          _iNext = i;
          _ctMade++;
        }
      }
    }
  }}
spent:
  QueryPerformanceCounter(&liNow);
  _llSpent += liNow.QuadPart - liFrom.QuadPart;
  _ctFrames++;
  if (!bAll) return;
  _bDue = FALSE;
  _ctWorlds++;
  ULONG ct = 0;
  double dMB = 0.0;
  Cache(ct, dMB);
  _strLast.PrintF("%s: %u of %d made in %.0f ms over %u frames; Sam's cache %u maps, %.1f MB",
    pwo->wo_fnmFileName.FileName().str_String, _ctMade, i, _llSpent * 1000.0 / liFreq.QuadPart, _ctFrames, ct, dMB);
  US_LOG(SB_TAG " shadows ahead: %s\n", _strLast.str_String);
};

CTString Status(void) {
  ULONG ct = 0;
  double dMB = 0.0;
  Cache(ct, dMB);
  CTString str;
  str.PrintF("shadows ahead: %s%s; Sam's cache now %u shadow maps, %.1f MB; the last world's: %s",
    !_bHooked ? "not hooked - Sam's own" : (us_bShadowsAhead ? "ours" : "Sam's own"),
    _bDue && Keeping() ? CTString(0, " (making: %d so far)", _iNext).str_String : "", ct, dMB, _strLast.str_String);
  return str;
};

}; // namespace
