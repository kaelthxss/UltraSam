/* UltraSam - where the sweeps' rays are cast from, and the boss's body they meet (Sweep.h) */
#include "StdH.h"
#include "Sweep.h"
#include "SBridge.h"
#include "Player.h"
#include "Music.h"
#include <Engine/Templates/BSP.h>
#include <Engine/Templates/BSP_internal.h>
#include <vector>

namespace sweep {

// (0: every ray with no origin, as before 2026-10-27)
INDEX us_bRaysFromSectors = TRUE;
INDEX us_bPointBlank = TRUE;
INDEX us_iSweepDebug = 0;   // (debugging: the next this many rays left with no origin - where they start, and why)
static ULONG _ctFromPlayer = 0, _ctFromProxy = 0, _ctFromNone = 0, _ctLeftOut = 0, _ctOutside = 0;
INDEX us_bUnseenBodies = TRUE;
static ULONG _ctUnseenMet = 0;   // our rays that met the boss's body the engine's didn't
// (the world's sectors that sort entities into sectors - its zoning brushes', their first mips: known at its first ray)
static std::vector<CBrushSector *> _apbscZoning;
static BOOL _bZoningKnown = FALSE;
// (their boxes' box: a point out of it is in none of them - told at once, not sector by sector)
static FLOAT3D _vZoningMin(0, 0, 0), _vZoningMax(0, 0, 0);
static BOOL _bZoningBox = FALSE;

void Reset(void) {
  _apbscZoning.clear();
  _bZoningKnown = FALSE;
  _bZoningBox = FALSE;
};

static BOOL InZoningBox(const FLOAT3D &v) {
  if (!_bZoningBox) return TRUE;
  for (INDEX a = 1; a <= 3; a++) {
    if (v(a) < _vZoningMin(a) || v(a) > _vZoningMax(a)) return FALSE;
  }
  return TRUE;
};

static void KnowZoning(CWorld *pwo) {
  if (_bZoningKnown) return;
  _bZoningKnown = TRUE;
  FOREACHINDYNAMICARRAY(pwo->wo_baBrushes.ba_abrBrushes, CBrush3D, itbr) {
    if (itbr->br_penEntity == NULL || !(itbr->br_penEntity->GetFlags() & ENF_ZONING)) continue;
    CBrushMip *pbm = itbr->GetFirstMip();
    if (pbm == NULL) continue;
    FOREACHINDYNAMICARRAY(pbm->bm_abscSectors, CBrushSector, itbsc) {
      _apbscZoning.push_back(&*itbsc);
      const FLOATaabbox3D &box = itbsc->bsc_boxBoundingBox;
      for (INDEX a = 1; a <= 3; a++) {
        if (!_bZoningBox || box.Min()(a) < _vZoningMin(a)) _vZoningMin(a) = box.Min()(a);
        if (!_bZoningBox || box.Max()(a) > _vZoningMax(a)) _vZoningMax(a) = box.Max()(a);
      }
      _bZoningBox = TRUE;
    }
  }
};

// The point in the sector: its box, then down its BSP tree to a leaf - the engine's own TestSphere (not exported) for a
// point. The tree is in the world's space, as its box is (SeriousBridge's water test reads it so): turned into its
// brush's own, a point missed every sector of a world brush not at the origin - the Valley of the Kings' is 96 m down,
// its rays all from none and the eyes "out of the map" standing in it (2026-11-14)
BOOL InSector(CBrushSector *pbsc, const FLOAT3D &v) {
  const FLOATaabbox3D &box = pbsc->bsc_boxBoundingBox;
  for (INDEX a = 1; a <= 3; a++) {
    if (v(a) < box.Min()(a) || v(a) > box.Max()(a)) return FALSE;
  }
  const DOUBLE3D vD(v(1), v(2), v(3));
  const BSPNode<DOUBLE, 3> *pbn = pbsc->bsc_bspBSPTree.bt_pbnRoot;
  while (pbn != NULL && pbn->bn_bnlLocation == BNL_BRANCH) {
    pbn = pbn->PointDistance(vD) >= 0.0 ? pbn->bn_pbnFront : pbn->bn_pbnBack;
  }
  return pbn != NULL && pbn->bn_bnlLocation == BNL_INSIDE;
};

BOOL InWorld(CWorld *pwo, const FLOAT3D &v) {
  if (pwo == NULL) return FALSE;
  KnowZoning(pwo);
  if (!InZoningBox(v)) return FALSE;
  for (size_t i = 0; i < _apbscZoning.size(); i++) {
    if (InSector(_apbscZoning[i], v)) return TRUE;
  }
  return FALSE;
};

FLOAT WorldSpan(CWorld *pwo) {
  if (pwo == NULL) return 0.0f;
  KnowZoning(pwo);
  return _bZoningBox ? (_vZoningMax - _vZoningMin).Length() : 0.0f;
};

// An entity of the sector no ray of ours meets - none drawn, or an editor's model (a marker, a light, a sound): a ray with
// it for its origin runs from its sectors, it left out as it would be anyway
static CEntity *Proxy(CBrushSector *pbsc) {
  {FOREACHDSTOFSRC(pbsc->bsc_rsEntities, CEntity, en_rdSectors, pen)
    if (pen->GetFlags() & ENF_DELETED) continue;
    // (not the boss's body drawn by particles: our rays meet it - AlsoUnseen, the origin left out)
    if (pen->GetRenderType() == CEntity::RT_NONE || (pen->GetRenderType() == CEntity::RT_EDITORMODEL && !UsBody(pen))) {
      return pen;
    }
  ENDFOR}
  return NULL;
};

CEntity *CastFrom(const FLOAT3D &v, BOOL *pbInNone) {
  if (pbInNone != NULL) *pbInNone = FALSE;
  CEntity *pen = us_bRaysFromSectors ? player::Local() : NULL;
  if (pen != NULL) {
    {FOREACHSRCOFDST(pen->en_rdSectors, CBrushSector, bsc_rsEntities, pbsc)
      if (InSector(pbsc, v)) {
        _ctFromPlayer++;
        return pen;
      }
    ENDFOR}
    // (not in his: the world's sector holding it, by an entity of it)
    KnowZoning(pen->GetWorld());
    BOOL bInOne = FALSE;
    for (size_t i = 0; i < _apbscZoning.size() && InZoningBox(v); i++) {
      if (!InSector(_apbscZoning[i], v)) continue;
      bInOne = TRUE;
      CEntity *penProxy = Proxy(_apbscZoning[i]);
      if (penProxy == NULL) continue;
      _ctFromProxy++;
      return penProxy;
    }
    if (!bInOne && pbInNone != NULL) {
      *pbInNone = TRUE;
      _ctLeftOut++;
      return NULL;
    }
    if (us_iSweepDebug > 0) {
      us_iSweepDebug--;
      US_LOG(SB_TAG " sweeps: a ray from %.2f %.2f %.2f with no origin - %s\n", v(1), v(2), v(3), bInOne ?
        "its sector has no entity to start from" : "in no sector (in a wall, under a floor, out of the map)");
    }
  }
  _ctFromNone++;
  return NULL;
};

CEntity *CastFromTo(const FLOAT3D &v0, const FLOAT3D &v1, BOOL &bOut) {
  bOut = FALSE;
  BOOL bNone0 = FALSE;
  CEntity *pen = CastFrom(v0, &bNone0);
  if (!bNone0) return pen;
  CEntity *penP = player::Local();
  if (penP != NULL && !InWorld(penP->GetWorld(), v1)) {
    bOut = TRUE;
    _ctOutside++;
  }
  return pen;
};

void AlsoUnseen(CCastRay &cr) {
  if (!us_bUnseenBodies || cr.cr_ttHitModels == CCastRay::TT_NONE) return;
  CEntity *pen = music::Boss();
  if (pen == NULL || pen->GetRenderType() == CEntity::RT_MODEL || !UsBody(pen)) return;
  if (pen == cr.cr_penOrigin || pen == cr.cr_penIgnore) return;
  FLOAT3D vDir = cr.cr_vTarget - cr.cr_vOrigin;
  const FLOAT fLen = vDir.Length();
  if (fLen < 1e-6f) return;
  vDir /= fLen;
  // (nearer than what the engine's met - or the ray's end)
  FLOAT fNear = cr.cr_penHit != NULL ? cr.cr_fHitDistance : fLen;
  BOOL bMet = FALSE;
  const CCollisionInfo *pci = pen->en_pciCollisionInfo;
  for (INDEX i = 0; i < pci->ci_absSpheres.Count(); i++) {
    const CMovingSphere &ms = pci->ci_absSpheres[i];
    const FLOAT3D vC = ms.ms_vCenter * pen->en_mRotation + pen->GetPlacement().pl_PositionVector;
    const FLOAT r = ms.ms_fR + cr.cr_fTestR;
    // (where the line goes into it - begun in it: within the ray's own radius still, as the engine's)
    const FLOAT3D vToC = vC - cr.cr_vOrigin;
    const FLOAT fAlong = vToC % vDir;
    const FLOAT fOff2 = (vToC % vToC) - fAlong * fAlong;
    if (fOff2 > r * r) continue;
    const FLOAT fIn = fAlong - Sqrt(r * r - fOff2);
    if (fIn <= -cr.cr_fTestR || fIn >= fNear) continue;
    fNear = fIn;
    bMet = TRUE;
  }
  if (!bMet) return;
  cr.cr_penHit = pen;
  cr.cr_fHitDistance = fNear;
  cr.cr_vHit = cr.cr_vOrigin + vDir * fNear;
  cr.cr_pbpoBrushPolygon = NULL;
  _ctUnseenMet++;
};

CTString Status(void) {
  return CTString(0, "sweeps: %lu rays from the player's sectors, %lu from another's (by an entity there no ray meets), "
    "%lu with no origin (each of the level's entities looked at), %lu left out (from in no sector: a wall, under a floor), "
    "%lu out of the world at both ends (none cast); %u sectors sort the world; the boss's unseen body %s, met %lu times",
    _ctFromPlayer, _ctFromProxy, _ctFromNone, _ctLeftOut, _ctOutside, (ULONG)_apbscZoning.size(),
    us_bUnseenBodies ? "on" : "off", _ctUnseenMet);
};

}; // namespace
