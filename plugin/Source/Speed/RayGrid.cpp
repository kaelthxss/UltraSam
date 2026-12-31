/* UltraSam - the empty-space grid (RayGrid.h). */
#include "StdH.h"
#include "RayGrid.h"
#include "SBridge.h"
#include "Perf.h"
#include <Engine/Terrain/TerrainArchive.h>
#include <vector>
#include <algorithm>
#include <utility>
#include <math.h>

namespace raygrid {

INDEX us_bRayGrid = TRUE;
INDEX us_iRayGridCheck = 0;
INDEX us_bRayGridNear = TRUE;

// (m) round every polygon, its plane and every ray: their floats' error - a millimetre or so kilometres out - far under it
static const double MARGIN = 0.05;
static const double MIN_CELL = 2.0;
static const INDEX MAX_CELLS = 32 * 1024 * 1024;
// (a sector's polygons near a ray this few apart tested in one go: those between can't meet it - tested all the same)
static const INDEX RUN_GAP = 8;

// a polygon of a brush that stays: its vertices' box, its plane (n . v - d); its flags, its sector (in _aSecs) and its
// place among that sector's polygons
struct Poly {
  double adLo[3], adHi[3];
  double adN[3], dD;
  ULONG ulFlags;
  ULONG iSec;
  INDEX iInSec;
};

// a sector of a brush that stays: its mip, its brush (in _aEnts), its polygons when the grid was made
struct Sec {
  CBrushSector *pbsc;
  CBrushMip *pbm;
  ULONG iEnt;
  INDEX ctPolys;
};

// a brush that stays (its entity not kept by us: found among the world's entities before anything of it is touched)
struct Ent {
  CEntity *pen;
  CBrush3D *pbr;
  INDEX iInWorld;   // its place among the world's entities when last looked
  BOOL bEmptyMip;   // a mip of no sectors: a ray from none meets it as a model (the engine's TestModel), wherever it is
};

// a brush that moves (movable itself, or set on something that is): where it is looked at, not in the grid
struct Mover {
  CEntity *pen;          // (a reference of ours on it - never let go: RayGrid.h)
  CPlacement3D pl;       // where it was when its box was taken
  FLOATaabbox3D box;     // its mips' boxes there (the world's space)
  BOOL bBox;
  INDEX iInWorld;
  BOOL bEmptyMip;
};

// what a ray from none near something tests, in the engine's order: a brush that stays (kind 0: its near polygons are
// _aiNear[iP0..iP1)) or one that moves (kind 1: all of it)
struct Test {
  INDEX iInWorld;
  INDEX iKind;
  ULONG i;
  ULONG iP0, iP1;
};

static CWorld *_pwo = NULL;
static BOOL _bTried = FALSE, _bOk = FALSE;
static const char *_strWhyNot = "not made yet";
// the grid's box (the level's thick of polygons - far scenery outside it: a ray reaching out of it cast as ever)
static double _adMin[3] = { 0, 0, 0 }, _adMax[3] = { 0, 0, 0 };
static double _adWorld[3] = { 0, 0, 0 };   // (all the polygons' box's size, for the status)
static double _fCell = 4.0, _fInv = 0.25;
static INDEX _an[3] = { 0, 0, 0 };
static std::vector<Poly> _aPolys;
static std::vector<Sec> _aSecs;
static std::vector<Ent> _aEnts;
static std::vector<ULONG> _aiAlways;    // the brushes that stay with an empty mip (in _aEnts)
static BOOL _bAlways = FALSE;           // some brush with an empty mip: tested on every ray from none
static std::vector<ULONG> _aulBits;     // the cells some polygon passes through
static std::vector<ULONG> _aulRank;     // marked cells before each word of _aulBits
static std::vector<ULONG> _aulStart;    // a marked cell's (by its rank) first polygon in _aulList (one more at the end)
static std::vector<ULONG> _aulList;     // each marked cell's polygons
static std::vector<ULONG> _aulStamp;    // (a polygon looked at for this ray already)
static ULONG _ulRay = 0;
static std::vector<Mover> _aMovers;
static std::vector<ULONG> _aiNear;      // (a ray's polygons near it)
static std::vector<Test> _aTests;
static INDEX _ctBrushesSeen = 0;   // the world's brushes when last looked (more since: made again)
static BOOL _bEmptyBrushes = FALSE;
static INDEX _ctBuilds = 0, _ctBrushes = 0, _ctMarked = 0, _ctPortals = 0;
static double _dBuildMs = 0.0;
static ULONG _ctAsked = 0, _ctLeftOut = 0, _ctNear = 0, _ctNearMover = 0, _ctOutside = 0, _ctNotFor = 0, _ctChecked = 0,
  _ctWrong = 0, _ctPointDiff = 0;
static ULONG _ctNearCast = 0, _ctNearAborted = 0, _ctRescans = 0, _ctNearChecked = 0, _ctNearWrong = 0;
static double _dPolysTested = 0.0, _dNearPolys = 0.0;

void Reset(void) {
  // (the movers' entities belong to a world gone: forgotten, not let go - Pickups.cpp's Item says why)
  _aMovers.clear();
  _aPolys.clear();
  _aSecs.clear();
  _aEnts.clear();
  _aiAlways.clear();
  _bAlways = FALSE;
  _aulBits.clear();
  _aulRank.clear();
  _aulStart.clear();
  _aulList.clear();
  _aulStamp.clear();
  _aiNear.clear();
  _aTests.clear();
  _pwo = NULL;
  _bTried = FALSE;
  _bOk = FALSE;
  _strWhyNot = "not made yet";
  _ctBrushesSeen = 0;
  _bEmptyBrushes = FALSE;
  _ctBuilds = _ctBrushes = _ctMarked = _ctPortals = 0;
  _dBuildMs = 0.0;
  _ctAsked = _ctLeftOut = _ctNear = _ctNearMover = _ctOutside = _ctNotFor = _ctChecked = _ctWrong = _ctPointDiff = 0;
  _ctNearCast = _ctNearAborted = _ctRescans = _ctNearChecked = _ctNearWrong = 0;
  _dPolysTested = _dNearPolys = 0.0;
};

static inline ULONG Pop(ULONG x) {
  x = x - ((x >> 1) & 0x55555555UL);
  x = (x & 0x33333333UL) + ((x >> 2) & 0x33333333UL);
  return (((x + (x >> 4)) & 0x0F0F0F0FUL) * 0x01010101UL) >> 24;
};
static inline BOOL Bit(INDEX i) { return (_aulBits[i >> 5] >> (i & 31)) & 1; };
// (a marked cell's place among the marked ones)
static inline ULONG Rank(INDEX i) {
  return _aulRank[i >> 5] + Pop(_aulBits[i >> 5] & ((1UL << (i & 31)) - 1UL));
};
static inline INDEX Cell(INDEX ix, INDEX iy, INDEX iz) { return (ix * _an[1] + iy) * _an[2] + iz; };

// The cells a box (the world's space) touches: FALSE - none, it's all out of the grid
static BOOL Range(const double *pdLo, const double *pdHi, INDEX *pi0, INDEX *pi1) {
  for (INDEX a = 0; a < 3; a++) {
    const double lo = (pdLo[a] - _adMin[a]) * _fInv, hi = (pdHi[a] - _adMin[a]) * _fInv;
    if (hi < 0.0 || lo >= (double)_an[a]) return FALSE;
    pi0[a] = lo < 0.0 ? 0 : (INDEX)lo;
    pi1[a] = hi >= (double)_an[a] ? _an[a] - 1 : (INDEX)hi;
  }
  return TRUE;
};

// Each cell the polygon passes through: round its box (with the margin), its plane within the margin of the cell
template <class F> static void ForCells(const Poly &p, F &f) {
  double adLo[3], adHi[3];
  for (INDEX a = 0; a < 3; a++) { adLo[a] = p.adLo[a] - MARGIN; adHi[a] = p.adHi[a] + MARGIN; }
  INDEX ai0[3], ai1[3];
  if (!Range(adLo, adHi, ai0, ai1)) return;
  const double fReach = (fabs(p.adN[0]) + fabs(p.adN[1]) + fabs(p.adN[2])) * (_fCell * 0.5 + MARGIN);
  for (INDEX ix = ai0[0]; ix <= ai1[0]; ix++) {
    const double cx = _adMin[0] + (ix + 0.5) * _fCell;
    for (INDEX iy = ai0[1]; iy <= ai1[1]; iy++) {
      const double cy = _adMin[1] + (iy + 0.5) * _fCell;
      for (INDEX iz = ai0[2]; iz <= ai1[2]; iz++) {
        const double cz = _adMin[2] + (iz + 0.5) * _fCell;
        if (fabs(p.adN[0] * cx + p.adN[1] * cy + p.adN[2] * cz - p.dD) <= fReach) f(Cell(ix, iy, iz));
      }
    }
  }
};

struct MarkCell {
  void operator()(INDEX c) {
    ULONG &ul = _aulBits[c >> 5];
    const ULONG ulBit = 1UL << (c & 31);
    if (!(ul & ulBit)) { ul |= ulBit; _ctMarked++; }
  }
};
struct CountCell {
  void operator()(INDEX c) { _aulStart[Rank(c) + 1]++; }
};
struct ListCell {
  std::vector<ULONG> *paulAt;
  ULONG ulPoly;
  void operator()(INDEX c) { _aulList[(*paulAt)[Rank(c)]++] = ulPoly; }
};

// (a polygon a ray not asking for portals can meet: one from an entity meets any not passable nor shot through if
// physical, any not a portal nor an occluder if not; one from none asking for no portals any not a portal - so all are
// kept but portals one can pass or shoot through. A ray from none asking for portals: any)
static inline BOOL Meetable(ULONG ulFlags) {
  return !((ulFlags & BPOF_PORTAL) && (ulFlags & (BPOF_PASSABLE | BPOF_SHOOTTHRU)));
};

// (moves: movable itself, or something it's set on is - a door's frame on the door)
static BOOL Moves(CEntity *pen) {
  for (INDEX i = 0; pen != NULL && i < 32; i++, pen = pen->en_penParent) {
    if (IsDerivedFromClass(pen, "MovableEntity")) return TRUE;
  }
  return FALSE;
};

// (the q-th of the values, 0..1)
static double Quantile(std::vector<double> &ad, double q) {
  const size_t i = Min((size_t)(q * (ad.size() - 1) + 0.5), ad.size() - 1);
  std::nth_element(ad.begin(), ad.begin() + i, ad.end());
  return ad[i];
};

static void Build(CWorld *pwo) {
  const double d0 = perf::Now();
  _pwo = pwo;
  _bTried = TRUE;
  _bOk = FALSE;
  _ctBuilds++;
  _aPolys.clear();
  _aSecs.clear();
  _aEnts.clear();
  _aiAlways.clear();
  _bAlways = FALSE;
  _aulBits.clear();
  _aulRank.clear();
  _aulStart.clear();
  _aulList.clear();
  _aulStamp.clear();
  _bEmptyBrushes = FALSE;
  _ctBrushes = _ctMarked = _ctPortals = 0;
  _ctBrushesSeen = pwo->wo_baBrushes.ba_abrBrushes.Count();
  if (_ctBuilds > 8) { _strWhyNot = "brushes keep being made in this world"; return; }
  if (pwo->wo_taTerrains.ta_atrTerrains.Count() > 0) { _strWhyNot = "a terrain in this world"; return; }
  double adAllLo[3] = { 1e30, 1e30, 1e30 }, adAllHi[3] = { -1e30, -1e30, -1e30 };
  FOREACHINDYNAMICARRAY(pwo->wo_baBrushes.ba_abrBrushes, CBrush3D, itbr) {
    CEntity *pen = itbr->br_penEntity;
    if (pen == NULL || (pen->en_ulFlags & ENF_DELETED) || pen->en_RenderType != CEntity::RT_BRUSH) continue;
    BOOL bEmptyMip = FALSE;
    {FOREACHINLIST(CBrushMip, bm_lnInBrush, itbr->br_lhBrushMips, itbm) {
      if (itbm->bm_abscSectors.Count() == 0) bEmptyMip = TRUE;
    }}
    if (bEmptyMip) _bEmptyBrushes = TRUE;
    if (Moves(pen)) {
      BOOL bKnown = FALSE;
      for (size_t i = 0; i < _aMovers.size() && !bKnown; i++) bKnown = _aMovers[i].pen == pen;
      if (!bKnown) {
        Mover m;
        m.pen = pen;
        m.bBox = FALSE;
        m.iInWorld = -1;
        m.bEmptyMip = bEmptyMip;
        pen->AddReference();
        _aMovers.push_back(m);
      }
      continue;
    }
    _ctBrushes++;
    const ULONG iEnt = (ULONG)_aEnts.size();
    Ent e;
    e.pen = pen;
    e.pbr = itbr;
    e.iInWorld = -1;
    e.bEmptyMip = bEmptyMip;
    _aEnts.push_back(e);
    if (bEmptyMip) _aiAlways.push_back(iEnt);
    // (its polygons in the engine's order: mip by mip, sector by sector, each sector's in its array's order - portals too)
    {FOREACHINLIST(CBrushMip, bm_lnInBrush, itbr->br_lhBrushMips, itbm) {
      FOREACHINDYNAMICARRAY(itbm->bm_abscSectors, CBrushSector, itbsc) {
        CStaticArray<CBrushPolygon> &abpo = itbsc->bsc_abpoPolygons;
        Sec s;
        s.pbsc = itbsc;
        s.pbm = itbm;
        s.iEnt = iEnt;
        s.ctPolys = abpo.Count();
        const ULONG iSec = (ULONG)_aSecs.size();
        _aSecs.push_back(s);
        for (INDEX iPo = 0; iPo < abpo.Count(); iPo++) {
          CBrushPolygon &bpo = abpo[iPo];
          if (bpo.bpo_pbplPlane == NULL) continue;
          Poly p;
          for (INDEX a = 0; a < 3; a++) { p.adLo[a] = 1e30; p.adHi[a] = -1e30; }
          BOOL bAny = FALSE;
          FOREACHINSTATICARRAY(bpo.bpo_abpePolygonEdges, CBrushPolygonEdge, itbpe) {
            const CBrushEdge *pbed = itbpe->bpe_pbedEdge;
            const FLOAT3D *apv[2] = { &pbed->bed_pbvxVertex0->bvx_vAbsolute, &pbed->bed_pbvxVertex1->bvx_vAbsolute };
            for (INDEX k = 0; k < 2; k++) {
              for (INDEX a = 0; a < 3; a++) {
                const double v = (*apv[k])(a + 1);
                if (v < p.adLo[a]) p.adLo[a] = v;
                if (v > p.adHi[a]) p.adHi[a] = v;
              }
            }
            bAny = TRUE;
          }
          if (!bAny) continue;
          const FLOATplane3D &pl = bpo.bpo_pbplPlane->bpl_plAbsolute;
          for (INDEX a = 0; a < 3; a++) {
            p.adN[a] = pl(a + 1);
            if (p.adLo[a] < adAllLo[a]) adAllLo[a] = p.adLo[a];
            if (p.adHi[a] > adAllHi[a]) adAllHi[a] = p.adHi[a];
          }
          p.dD = pl.Distance();
          p.ulFlags = bpo.bpo_ulFlags;
          p.iSec = iSec;
          p.iInSec = iPo;
          if (p.ulFlags & BPOF_PORTAL) _ctPortals++;
          _aPolys.push_back(p);
        }
      }
    }}
  }
  _bAlways = !_aiAlways.empty();
  for (size_t i = 0; i < _aMovers.size(); i++) if (_aMovers[i].bEmptyMip) _bAlways = TRUE;
  if (_aPolys.empty()) { _strWhyNot = "no polygon to mark"; return; }
  // the grid's box: where the level's polygons are thick - their middles' 1st to 99th hundredths, a quarter more round
  // (256 m at least: a rocket ride goes high), within all of theirs; a sky's far box, distant scenery out of it
  {
    std::vector<double> ad(_aPolys.size());
    for (INDEX a = 0; a < 3; a++) {
      for (size_t i = 0; i < _aPolys.size(); i++) ad[i] = (_aPolys[i].adLo[a] + _aPolys[i].adHi[a]) * 0.5;
      const double lo = Quantile(ad, 0.01), hi = Quantile(ad, 0.99);
      const double fMore = Max(256.0, (hi - lo) * 0.25);
      _adMin[a] = Max(lo - fMore, adAllLo[a] - 1.0);
      _adMax[a] = Min(hi + fMore, adAllHi[a] + 1.0);
      _adWorld[a] = adAllHi[a] - adAllLo[a];
    }
  }
  // its cells: cubes 2 m a side, or bigger to stay within MAX_CELLS (32 M: 4 MB marked, 4 MB counted)
  double adSize[3];
  for (INDEX a = 0; a < 3; a++) adSize[a] = Max(_adMax[a] - _adMin[a], 1.0);
  _fCell = Max(MIN_CELL, pow(adSize[0] * adSize[1] * adSize[2] / (double)MAX_CELLS, 1.0 / 3.0));
  for (;;) {
    double dCells = 1.0;
    for (INDEX a = 0; a < 3; a++) {
      _an[a] = (INDEX)ceil(adSize[a] / _fCell);
      if (_an[a] < 1) _an[a] = 1;
      dCells *= _an[a];
    }
    if (dCells <= (double)MAX_CELLS) break;
    _fCell *= 1.05;
  }
  _fInv = 1.0 / _fCell;
  for (INDEX a = 0; a < 3; a++) _adMax[a] = _adMin[a] + _an[a] * _fCell;
  const INDEX ctCells = _an[0] * _an[1] * _an[2];
  const INDEX ctWords = (ctCells + 31) / 32;
  // the cells each polygon passes through: marked; then each marked cell's polygons listed
  _aulBits.assign(ctWords, 0);
  MarkCell mark;
  for (size_t i = 0; i < _aPolys.size(); i++) ForCells(_aPolys[i], mark);
  _aulRank.assign(ctWords, 0);
  ULONG ulSum = 0;
  for (INDEX w = 0; w < ctWords; w++) {
    _aulRank[w] = ulSum;
    ulSum += Pop(_aulBits[w]);
  }
  _aulStart.assign(ulSum + 1, 0);
  CountCell count;
  for (size_t i = 0; i < _aPolys.size(); i++) ForCells(_aPolys[i], count);
  for (ULONG r = 0; r < ulSum; r++) _aulStart[r + 1] += _aulStart[r];
  _aulList.assign(_aulStart[ulSum], 0);
  std::vector<ULONG> aulAt(_aulStart.begin(), _aulStart.end() - 1);
  ListCell list;
  list.paulAt = &aulAt;
  for (size_t i = 0; i < _aPolys.size(); i++) {
    list.ulPoly = (ULONG)i;
    ForCells(_aPolys[i], list);
  }
  _aulStamp.assign(_aPolys.size(), 0);
  _ulRay = 0;
  _bOk = TRUE;
  _strWhyNot = "";
  _dBuildMs = (perf::Now() - d0) * 1000.0;
  US_LOG(SB_TAG " empty-space grid made: %.0f x %.0f x %.0f m of the level's %.0f x %.0f x %.0f, %d x %d x %d cells of "
    "%.2f m, %d marked (%.2f %%) by %d polygons (%d portals) of %d brushes in %d sectors, %lu listed, %d moving brushes "
    "looked at where they are, %d brushes with an empty mip, %.1f ms\n", _adMax[0] - _adMin[0], _adMax[1] - _adMin[1],
    _adMax[2] - _adMin[2], _adWorld[0], _adWorld[1], _adWorld[2], _an[0], _an[1], _an[2], _fCell, _ctMarked,
    100.0 * _ctMarked / ctCells, (INDEX)_aPolys.size(), _ctPortals, _ctBrushes, (INDEX)_aSecs.size(),
    (ULONG)_aulList.size(), (INDEX)_aMovers.size(), (INDEX)_aiAlways.size(), _dBuildMs);
};

static BOOL Ready(CWorld *pwo) {
  if (pwo != _pwo || !_bTried) {
    Build(pwo);
  } else {
    const INDEX ct = pwo->wo_baBrushes.ba_abrBrushes.Count();
    // (a brush made since: made again; one gone - all that's left is in it still)
    if (ct > _ctBrushesSeen) Build(pwo);
    else _ctBrushesSeen = ct;
  }
  return _bOk;
};

// The polygon could be met by the segment vS..vE (the ray as far as a meeting counts): the engine meets a polygon only
// from its front (the ray's origin not behind its plane), where the ray reaches its plane, inside it - so: not from
// behind it, the segment within the margin of its plane somewhere, and there within its box (with the margin)
static BOOL MayMeet(const Poly &p, const double *pdS, const double *pdE) {
  const double dS = p.adN[0] * pdS[0] + p.adN[1] * pdS[1] + p.adN[2] * pdS[2] - p.dD;
  if (dS < -MARGIN) return FALSE;
  const double dE = p.adN[0] * pdE[0] + p.adN[1] * pdE[1] + p.adN[2] * pdE[2] - p.dD;
  if (dS > MARGIN && dE > MARGIN) return FALSE;
  double t0 = 0.0, t1 = 1.0;
  const double dd = dE - dS;
  if (fabs(dd) > 1e-12) {
    double ta = (-MARGIN - dS) / dd, tb = (MARGIN - dS) / dd;
    if (ta > tb) { const double t = ta; ta = tb; tb = t; }
    if (ta > t0) t0 = ta;
    if (tb < t1) t1 = tb;
    if (t0 > t1) return FALSE;
  }
  for (INDEX a = 0; a < 3; a++) {
    const double v0 = pdS[a] + (pdE[a] - pdS[a]) * t0, v1 = pdS[a] + (pdE[a] - pdS[a]) * t1;
    if (Max(v0, v1) < p.adLo[a] - 2.0 * MARGIN || Min(v0, v1) > p.adHi[a] + 2.0 * MARGIN) return FALSE;
  }
  return TRUE;
};

// The world near the segment: within the grid's box, each piece of it no longer than a cell - its box with the margin -
// only through cells whose polygons it can't meet. 0: nothing near; 1: something near; 2: out of the box.
// bPortals: portals too (a ray from none asking to meet them); paiAll: each polygon it could meet listed there (else the
// first one found is enough)
static INDEX WorldNear(const FLOAT3D &v0, const FLOAT3D &v1, BOOL bPortals, std::vector<ULONG> *paiAll) {
  double adS[3], adE[3];
  for (INDEX a = 0; a < 3; a++) {
    adS[a] = v0(a + 1);
    adE[a] = v1(a + 1);
    if (Min(adS[a], adE[a]) - MARGIN < _adMin[a] || Max(adS[a], adE[a]) + MARGIN > _adMax[a]) return 2;
  }
  _ulRay++;
  if (_ulRay == 0) {
    std::fill(_aulStamp.begin(), _aulStamp.end(), 0UL);
    _ulRay = 1;
  }
  const BOOL bFirst = paiAll == NULL;
  const FLOAT3D vD = v1 - v0;
  INDEX ct = (INDEX)ceil(vD.Length() * _fInv);
  if (ct < 1) ct = 1;
  FLOAT3D vA = v0;
  ULONG ctTested = 0;
  INDEX iNear = 0;
  for (INDEX k = 1; k <= ct && !(bFirst && iNear); k++) {
    const FLOAT3D vB = k == ct ? v1 : v0 + vD * ((FLOAT)k / (FLOAT)ct);
    double adLo[3], adHi[3];
    for (INDEX a = 0; a < 3; a++) {
      adLo[a] = (double)Min(vA(a + 1), vB(a + 1)) - MARGIN;
      adHi[a] = (double)Max(vA(a + 1), vB(a + 1)) + MARGIN;
    }
    INDEX ai0[3], ai1[3];
    if (Range(adLo, adHi, ai0, ai1)) {
      for (INDEX ix = ai0[0]; ix <= ai1[0] && !(bFirst && iNear); ix++) {
        for (INDEX iy = ai0[1]; iy <= ai1[1] && !(bFirst && iNear); iy++) {
          for (INDEX iz = ai0[2]; iz <= ai1[2] && !(bFirst && iNear); iz++) {
            const INDEX c = Cell(ix, iy, iz);
            if (!Bit(c)) continue;
            const ULONG r = Rank(c);
            for (ULONG j = _aulStart[r]; j < _aulStart[r + 1]; j++) {
              const ULONG ulPoly = _aulList[j];
              if (_aulStamp[ulPoly] == _ulRay) continue;
              _aulStamp[ulPoly] = _ulRay;
              const Poly &p = _aPolys[ulPoly];
              if (!bPortals && !Meetable(p.ulFlags)) continue;
              ctTested++;
              if (!MayMeet(p, adS, adE)) continue;
              iNear = 1;
              if (bFirst) break;
              paiAll->push_back(ulPoly);
            }
          }
        }
      }
    }
    vA = vB;
  }
  _dPolysTested += ctTested;
  return iNear;
};

// (the segment through the box with the margin - its slabs)
static BOOL SegmentInBox(const FLOAT3D &v0, const FLOAT3D &v1, const FLOATaabbox3D &box) {
  double t0 = 0.0, t1 = 1.0;
  for (INDEX a = 1; a <= 3; a++) {
    const double lo = box.Min()(a) - MARGIN, hi = box.Max()(a) + MARGIN;
    const double p = v0(a), d = (double)v1(a) - (double)v0(a);
    if (fabs(d) < 1e-9) {
      if (p < lo || p > hi) return FALSE;
      continue;
    }
    double ta = (lo - p) / d, tb = (hi - p) / d;
    if (ta > tb) { const double t = ta; ta = tb; tb = t; }
    if (ta > t0) t0 = ta;
    if (tb < t1) t1 = tb;
    if (t0 > t1) return FALSE;
  }
  return TRUE;
};

// A moving brush where it is now near the segment (its box taken again only when it has moved: a brush's polygons are
// where its placement puts them - the engine works them out again on each SetPlacement)
static BOOL MoverBoxNear(Mover &m, const FLOAT3D &v0, const FLOAT3D &v1) {
  CEntity *pen = m.pen;
  // (gone: its brush with it - our reference keeps only the entity's own memory)
  if ((pen->en_ulFlags & ENF_DELETED) || pen->en_RenderType != CEntity::RT_BRUSH || pen->en_pbrBrush == NULL) return FALSE;
  if (!m.bBox || memcmp(&m.pl, &pen->en_plPlacement, sizeof(CPlacement3D)) != 0) {
    m.box = FLOATaabbox3D();
    FOREACHINLIST(CBrushMip, bm_lnInBrush, pen->en_pbrBrush->br_lhBrushMips, itbm) m.box |= itbm->bm_boxBoundingBox;
    m.pl = pen->en_plPlacement;
    m.bBox = TRUE;
  }
  return !m.box.IsEmpty() && SegmentInBox(v0, v1, m.box);
};
static BOOL MoverNear(const FLOAT3D &v0, const FLOAT3D &v1) {
  for (size_t i = 0; i < _aMovers.size(); i++) {
    if (MoverBoxNear(_aMovers[i], v0, v1)) return TRUE;
  }
  return FALSE;
};

// (its place among the world's entities, as last seen, still its own)
static BOOL InWorldStill(CWorld *pwo, CEntity *pen, INDEX i) {
  CDynamicContainer<CEntity> &cen = pwo->wo_cenEntities;
  return i >= 0 && i < cen.Count() && cen.sa_Array[i] == pen;
};
struct ByEntity {
  bool operator()(const std::pair<CEntity *, INDEX *> &a, const std::pair<CEntity *, INDEX *> &b) const {
    return a.first < b.first;
  }
};
// Each brush's place among the world's entities looked for again (the engine tests them in that order; an entity gone
// from the world puts the last one in its place). Not there: -1 - it's not in the world, the engine won't meet it
static void LookAgain(CWorld *pwo) {
  _ctRescans++;
  std::vector<std::pair<CEntity *, INDEX *> > a;
  a.reserve(_aEnts.size() + _aMovers.size());
  for (size_t i = 0; i < _aEnts.size(); i++) {
    _aEnts[i].iInWorld = -1;
    a.push_back(std::make_pair(_aEnts[i].pen, &_aEnts[i].iInWorld));
  }
  for (size_t i = 0; i < _aMovers.size(); i++) {
    _aMovers[i].iInWorld = -1;
    a.push_back(std::make_pair(_aMovers[i].pen, &_aMovers[i].iInWorld));
  }
  ByEntity by;
  std::sort(a.begin(), a.end(), by);
  CDynamicContainer<CEntity> &cen = pwo->wo_cenEntities;
  const INDEX ct = cen.Count();
  for (INDEX i = 0; i < ct; i++) {
    const std::pair<CEntity *, INDEX *> key(cen.sa_Array[i], (INDEX *)NULL);
    std::vector<std::pair<CEntity *, INDEX *> >::iterator it = std::lower_bound(a.begin(), a.end(), key, by);
    for (; it != a.end() && it->first == key.first; ++it) *it->second = i;
  }
};
struct ByPlaceInWorld {
  bool operator()(const Test &a, const Test &b) const { return a.iInWorld < b.iInWorld; }
};

// The engine's own test of the sector's polygons i0..i1 alone, in their order: its polygon array narrowed to them for
// the call (each polygon met is the sector's own, in its place - the array given back as it was right after)
static void TestRun(CCastRay &cr, CBrushSector *pbsc, INDEX i0, INDEX i1) {
  CStaticArray<CBrushPolygon> &abpo = pbsc->bsc_abpoPolygons;
  CBrushPolygon *pbpoWas = abpo.sa_Array;
  const INDEX ctWas = abpo.sa_Count;
  abpo.sa_Array = pbpoWas + i0;
  abpo.sa_Count = i1 - i0 + 1;
  cr.TestBrushSector(pbsc);
  abpo.sa_Array = pbpoWas;
  abpo.sa_Count = ctWas;
  _dNearPolys += i1 - i0 + 1;
};

// The hit point the engine's own way - CCastRay::Cast's last line, from the hit distance, in the FPU's mode of the moment
// (x87: ours, in SSE, came out a bit off in its last digit now and then for rays cast from the console, 28.11): the
// engine's own Cast on the world with no entities for the call - nothing tested, nothing else touched; what it met kept.
// (A ray from an entity made one from none for the call: its Cast would go through the sectors round it in earnest -
// the very test a left-out ray is spared; the point's sum is the same either way)
static void HitPointAsEngine(CWorld *pwo, CCastRay &cr) {
  CEntity *penHit = cr.cr_penHit;
  CBrushPolygon *pbpo = cr.cr_pbpoBrushPolygon;
  CBrushSector *pbsc = cr.cr_pbscBrushSector;
  CEntity *penOrigin = cr.cr_penOrigin;
  CDynamicContainer<CEntity> &cen = pwo->wo_cenEntities;
  const INDEX ctWas = cen.sa_UsedCount;
  cen.sa_UsedCount = 0;
  cr.cr_penOrigin = NULL;
  pwo->CastRay(cr);
  cr.cr_penOrigin = penOrigin;
  cen.sa_UsedCount = ctWas;
  cr.cr_penHit = penHit;
  cr.cr_pbpoBrushPolygon = pbpo;
  cr.cr_pbscBrushSector = pbsc;
};

// A ray from none near something: tested as the engine's CastRay does it (its TestWholeWorld - every brush of the world,
// in the order of the world's entities, its mip's every sector, each sector's every polygon), on what could meet it
// alone: the near polygons of the brushes that stay (the engine's own TestBrushSector on them, in their order), the
// moving brushes near it whole, those with an empty mip as the engine meets them (TestModel). What it skips can't meet
// the ray - the same met, as far, as the engine's own would give. FALSE: something not as the grid knew it - the ray left
// as it came (but its hit distance and what it met) for the engine to cast
static BOOL CastNear(CWorld *pwo, CCastRay &cr, const FLOAT3D &vEnd) {
  _aTests.clear();
  std::sort(_aiNear.begin(), _aiNear.end());
  // (a brush that stays: its near polygons together - the grid has each brush's in the engine's order)
  for (size_t k = 0; k < _aiNear.size();) {
    const ULONG iEnt = _aSecs[_aPolys[_aiNear[k]].iSec].iEnt;
    size_t k1 = k + 1;
    while (k1 < _aiNear.size() && _aSecs[_aPolys[_aiNear[k1]].iSec].iEnt == iEnt) k1++;
    Test t;
    t.iInWorld = -1;
    t.iKind = 0;
    t.i = iEnt;
    t.iP0 = (ULONG)k;
    t.iP1 = (ULONG)k1;
    _aTests.push_back(t);
    k = k1;
  }
  const size_t ctNear = _aTests.size();
  for (size_t i = 0; i < _aiAlways.size(); i++) {
    BOOL bListed = FALSE;
    for (size_t t = 0; t < ctNear && !bListed; t++) bListed = _aTests[t].i == _aiAlways[i];
    if (bListed) continue;
    Test t;
    t.iInWorld = -1;
    t.iKind = 0;
    t.i = _aiAlways[i];
    t.iP0 = t.iP1 = 0;
    _aTests.push_back(t);
  }
  for (size_t i = 0; i < _aMovers.size(); i++) {
    if (!_aMovers[i].bEmptyMip && !MoverBoxNear(_aMovers[i], cr.cr_vOrigin, vEnd)) continue;
    Test t;
    t.iInWorld = -1;
    t.iKind = 1;
    t.i = (ULONG)i;
    t.iP0 = t.iP1 = 0;
    _aTests.push_back(t);
  }
  // each where it is among the world's entities now
  BOOL bLooked = FALSE;
  for (size_t t = 0; t < _aTests.size(); t++) {
    Test &te = _aTests[t];
    CEntity *pen = te.iKind == 0 ? _aEnts[te.i].pen : _aMovers[te.i].pen;
    INDEX &iIn = te.iKind == 0 ? _aEnts[te.i].iInWorld : _aMovers[te.i].iInWorld;
    if (!InWorldStill(pwo, pen, iIn) && !bLooked) {
      LookAgain(pwo);
      bLooked = TRUE;
    }
    te.iInWorld = InWorldStill(pwo, pen, iIn) ? iIn : -1;
  }
  ByPlaceInWorld by;
  std::sort(_aTests.begin(), _aTests.end(), by);
  // as the engine's Cast begins
  cr.cr_pbpoBrushPolygon = NULL;
  cr.cr_pbscBrushSector = NULL;
  cr.cr_penHit = NULL;
  cr.cr_ulPassablePolygons = cr.cr_bPhysical ? (BPOF_PASSABLE | BPOF_SHOOTTHRU) : (BPOF_PORTAL | BPOF_OCCLUDER);
  const FLOAT fMipFactor = _wrpWorldRenderPrefs.GetManualMipBrushingFactor();
  for (size_t t = 0; t < _aTests.size(); t++) {
    const Test &te = _aTests[t];
    // (not in the world: the engine won't meet it)
    if (te.iInWorld < 0) continue;
    CEntity *pen = te.iKind == 0 ? _aEnts[te.i].pen : _aMovers[te.i].pen;
    if (pen == cr.cr_penIgnore) continue;
    // (a model, a field brush not asked for: none of these rays meets it)
    if (pen->en_RenderType != CEntity::RT_BRUSH) continue;
    CBrush3D *pbr = pen->en_pbrBrush;
    if (te.iKind == 0 && pbr != _aEnts[te.i].pbr) return FALSE;
    if (pbr == NULL) continue;
    CBrushMip *pbm = pbr->GetBrushMipByDistance(fMipFactor);
    if (pbm == NULL) continue;
    if (pbm->bm_abscSectors.Count() == 0) {
      cr.TestModel(pen);
      continue;
    }
    if (te.iKind == 1) {
      FOREACHINDYNAMICARRAY(pbm->bm_abscSectors, CBrushSector, itbsc) {
        if (itbsc->bsc_ulFlags & BSCF_HIDDEN) continue;
        cr.TestBrushSector(itbsc);
        _dNearPolys += itbsc->bsc_abpoPolygons.Count();
      }
      continue;
    }
    // its near polygons, sector by sector of the mip the engine tests, each sector's in runs
    for (ULONG k = te.iP0; k < te.iP1;) {
      const ULONG iSec = _aPolys[_aiNear[k]].iSec;
      ULONG k1 = k + 1;
      while (k1 < te.iP1 && _aPolys[_aiNear[k1]].iSec == iSec) k1++;
      const Sec &s = _aSecs[iSec];
      if (s.pbm == pbm && !(s.pbsc->bsc_ulFlags & BSCF_HIDDEN)) {
        if (s.pbsc->bsc_abpoPolygons.Count() != s.ctPolys || s.pbsc->bsc_pbmBrushMip != pbm) return FALSE;
        INDEX i0 = _aPolys[_aiNear[k]].iInSec, i1 = i0;
        for (ULONG j = k + 1; j < k1; j++) {
          const INDEX iPo = _aPolys[_aiNear[j]].iInSec;
          if (iPo - i1 <= RUN_GAP) {
            i1 = iPo;
            continue;
          }
          TestRun(cr, s.pbsc, i0, i1);
          i0 = i1 = iPo;
        }
        TestRun(cr, s.pbsc, i0, i1);
      }
      k = k1;
    }
  }
  // (as the engine's Cast ends)
  HitPointAsEngine(pwo, cr);
  return TRUE;
};

// A ray from none near something, tested on that alone (CastNear) - and with the check on cast all the same: the engine's
// own must be ours to the bit (what it met, the polygon, its sector, how far, where)
static void CastNearOrEngine(CWorld *pwo, CCastRay &cr, FLOAT fReach, const FLOAT3D &vEnd) {
  if (!CastNear(pwo, cr, vEnd)) {
    _ctNearAborted++;
    cr.cr_fHitDistance = fReach;
    pwo->CastRay(cr);
    return;
  }
  _ctNearCast++;
  if (!us_iRayGridCheck) return;
  CEntity *penOurs = cr.cr_penHit;
  CBrushPolygon *pbpoOurs = cr.cr_pbpoBrushPolygon;
  CBrushSector *pbscOurs = cr.cr_pbscBrushSector;
  const FLOAT fOurs = cr.cr_fHitDistance;
  const FLOAT3D vOurs = cr.cr_vHit;
  cr.cr_fHitDistance = fReach;
  pwo->CastRay(cr);
  _ctNearChecked++;
  if (cr.cr_penHit != penOurs || cr.cr_pbpoBrushPolygon != pbpoOurs || cr.cr_pbscBrushSector != pbscOurs ||
    memcmp(&cr.cr_fHitDistance, &fOurs, sizeof(FLOAT)) != 0 || memcmp(&cr.cr_vHit, &vOurs, sizeof(FLOAT3D)) != 0) {
    _ctNearWrong++;
    if (_ctNearWrong <= 10) {
      US_LOG(SB_TAG " empty-space grid NEAR WRONG: a ray %.3f %.3f %.3f -> %.3f %.3f %.3f: the engine met %s (%u) %.4f m "
        "along at %.3f %.3f %.3f, ours %s (%u) %.4f m at %.3f %.3f %.3f (same polygon %d, sector %d)\n", cr.cr_vOrigin(1),
        cr.cr_vOrigin(2), cr.cr_vOrigin(3), cr.cr_vTarget(1), cr.cr_vTarget(2), cr.cr_vTarget(3),
        cr.cr_penHit != NULL ? cr.cr_penHit->GetClass()->ec_pdecDLLClass->dec_strName : "nothing",
        cr.cr_penHit != NULL ? cr.cr_penHit->en_ulID : 0UL, cr.cr_fHitDistance, cr.cr_vHit(1), cr.cr_vHit(2), cr.cr_vHit(3),
        penOurs != NULL ? penOurs->GetClass()->ec_pdecDLLClass->dec_strName : "nothing",
        penOurs != NULL ? penOurs->en_ulID : 0UL, fOurs, vOurs(1), vOurs(2), vOurs(3),
        (INDEX)(cr.cr_pbpoBrushPolygon == pbpoOurs), (INDEX)(cr.cr_pbscBrushSector == pbscOurs));
    }
  }
};

void Cast(CWorld *pwo, CCastRay &cr) {
  if (pwo == NULL) return;
  _ctAsked++;
  // (a ray the grid can tell: brushes alone - models not tested. From an entity: physical, or no portals asked - left
  // out if nothing near, else cast as ever. From none (the engine's whole-world test): asking for brushes, no fields -
  // nothing near: left out; something near: tested on that alone. With us_bRayGridNear off one from none only left out,
  // asking for no portals, in a world of no brush with an empty mip)
  BOOL bFits = us_bRayGrid && cr.cr_ttHitModels == CCastRay::TT_NONE && !cr.cr_bAllowOverHit;
  const BOOL bFromNone = cr.cr_penOrigin == NULL;
  BOOL bNear = FALSE, bPortals = FALSE;
  if (bFits && bFromNone) {
    bFits = cr.cr_bHitBrushes && !cr.cr_bHitFields;
    bPortals = cr.cr_bHitPortals || cr.cr_bHitTranslucentPortals;
    bNear = us_bRayGridNear;
  } else if (bFits) {
    bFits = cr.cr_bPhysical || !cr.cr_bHitPortals;
  }
  if (!bFits || !Ready(pwo) || (bFromNone && !bNear && (bPortals || _bEmptyBrushes))) {
    _ctNotFor++;
    pwo->CastRay(cr);
    return;
  }
  // (the length a meeting counts within: the hit distance it starts with - the target's, a bit more)
  const FLOAT3D vD = cr.cr_vTarget - cr.cr_vOrigin;
  const FLOAT fLen = vD.Length();
  const FLOAT fReach = cr.cr_fHitDistance;
  if (!(fLen > 0.001f) || !(fReach >= 0.0f) || fReach > 100000.0f) {
    _ctNotFor++;
    pwo->CastRay(cr);
    return;
  }
  const FLOAT3D vEnd = cr.cr_vOrigin + vD * (fReach / fLen);
  _aiNear.clear();
  const INDEX iWorld = WorldNear(cr.cr_vOrigin, vEnd, bPortals, bNear ? &_aiNear : NULL);
  if (iWorld == 2) {
    _ctOutside++;
    pwo->CastRay(cr);
    return;
  }
  if (bNear) {
    if (iWorld != 0 || _bAlways || MoverNear(cr.cr_vOrigin, vEnd)) {
      CastNearOrEngine(pwo, cr, fReach, vEnd);
      return;
    }
  } else if (iWorld != 0) {
    _ctNear++;
    pwo->CastRay(cr);
    return;
  } else if (MoverNear(cr.cr_vOrigin, vEnd)) {
    _ctNearMover++;
    pwo->CastRay(cr);
    return;
  }
  // nothing near it: as the engine leaves a ray that met nothing (CCastRay::Cast) - its point the engine's own
  cr.cr_penHit = NULL;
  cr.cr_pbpoBrushPolygon = NULL;
  cr.cr_pbscBrushSector = NULL;
  HitPointAsEngine(pwo, cr);
  const FLOAT3D vHit = cr.cr_vHit;
  if (us_iRayGridCheck) {
    // (cast all the same: what it met must be nothing, where it ended ours)
    const FLOAT fBefore = cr.cr_fHitDistance;
    pwo->CastRay(cr);
    _ctChecked++;
    if (cr.cr_penHit != NULL) {
      _ctWrong++;
      if (_ctWrong <= 10) {
        US_LOG(SB_TAG " empty-space grid WRONG: a ray %.3f %.3f %.3f -> %.3f %.3f %.3f met %s (%u) %.3f m along, polygon "
          "flags 0x%08lx\n", cr.cr_vOrigin(1), cr.cr_vOrigin(2), cr.cr_vOrigin(3), cr.cr_vTarget(1), cr.cr_vTarget(2),
          cr.cr_vTarget(3), cr.cr_penHit->GetClass()->ec_pdecDLLClass->dec_strName, cr.cr_penHit->en_ulID,
          cr.cr_fHitDistance, cr.cr_pbpoBrushPolygon != NULL ? cr.cr_pbpoBrushPolygon->bpo_ulFlags : 0UL);
      }
    } else if (cr.cr_fHitDistance != fBefore || memcmp(&cr.cr_vHit, &vHit, sizeof(FLOAT3D)) != 0) {
      _ctPointDiff++;
    }
    return;
  }
  _ctLeftOut++;
  cr.cr_pbpoBrushPolygon = NULL;
  cr.cr_pbscBrushSector = NULL;
  cr.cr_penHit = NULL;
  cr.cr_ulPassablePolygons = cr.cr_bPhysical ? (BPOF_PASSABLE | BPOF_SHOOTTHRU) : (BPOF_PORTAL | BPOF_OCCLUDER);
  cr.cr_vHit = vHit;
};

// (a number 0..1 of a plain generator's)
static FLOAT Rnd(ULONG &ul) {
  ul = ul * 1664525UL + 1013904223UL;
  return (FLOAT)((ul >> 8) & 0xFFFFFF) / 16777216.0f;
};

void TestNear(CEntity *pen, INDEX ct) {
  if (pen == NULL || pen->GetWorld() == NULL) return;
  CWorld *pwo = pen->GetWorld();
  if (!Ready(pwo)) {
    US_LOG(SB_TAG " empty-space grid test: no grid (%s)\n", _strWhyNot);
    return;
  }
  const FLOAT3D vC = pen->GetPlacement().pl_PositionVector;
  // (the grid's polygons within 60 m of him)
  std::vector<ULONG> aiPolys;
  for (size_t i = 0; i < _aPolys.size(); i++) {
    const Poly &p = _aPolys[i];
    BOOL bIn = TRUE;
    for (INDEX a = 0; a < 3 && bIn; a++) bIn = p.adHi[a] > vC(a + 1) - 60.0 && p.adLo[a] < vC(a + 1) + 60.0;
    if (bIn) aiPolys.push_back((ULONG)i);
  }
  const INDEX iCheckWas = us_iRayGridCheck;
  us_iRayGridCheck = 1;
  const ULONG ctWrongWas = _ctNearWrong + _ctWrong, ctNearWas = _ctNearCast, ctLeftWas = _ctChecked;
  ULONG ul = 0x2545F491UL ^ _ctAsked;
  for (INDEX i = 0; i < ct; i++) {
    FLOAT3D v0, v1;
    if ((i & 1) && !aiPolys.empty()) {
      // (from a point of a polygon's box, a bit off its plane - either side - to a point of another's)
      const Poly &p = _aPolys[aiPolys[(size_t)(Rnd(ul) * aiPolys.size()) % aiPolys.size()]];
      for (INDEX a = 0; a < 3; a++) v0(a + 1) = (FLOAT)(p.adLo[a] + (p.adHi[a] - p.adLo[a]) * Rnd(ul));
      const FLOAT fOff = (Rnd(ul) - 0.3f) * 2.0f;
      v0 += FLOAT3D((FLOAT)p.adN[0], (FLOAT)p.adN[1], (FLOAT)p.adN[2]) * fOff;
      const Poly &q = _aPolys[aiPolys[(size_t)(Rnd(ul) * aiPolys.size()) % aiPolys.size()]];
      for (INDEX a = 0; a < 3; a++) v1(a + 1) = (FLOAT)(q.adLo[a] + (q.adHi[a] - q.adLo[a]) * Rnd(ul));
      FLOAT3D vD = v1 - v0;
      const FLOAT fLen = vD.Length();
      if (fLen > 60.0f) v1 = v0 + vD * (60.0f / fLen);
    } else {
      // (anywhere within 60 m of him, any way, 0.5 to 40 m long)
      const FLOAT x = (Rnd(ul) - 0.5f) * 120.0f, y = (Rnd(ul) - 0.3f) * 30.0f, z = (Rnd(ul) - 0.5f) * 120.0f;
      v0 = vC + FLOAT3D(x, y, z);
      const FLOAT dx = Rnd(ul) - 0.5f, dy = Rnd(ul) - 0.5f, dz = Rnd(ul) - 0.5f;
      FLOAT3D vDir(dx, dy, dz);
      if (vDir.Length() < 0.01f) vDir = FLOAT3D(0, -1, 0);
      vDir.SafeNormalize();
      v1 = v0 + vDir * (0.5f + Rnd(ul) * 39.5f);
    }
    if ((v1 - v0).Length() < 0.01f) continue;
    CCastRay cr(NULL, v0, v1);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    if (i % 3 == 0) {
      cr.cr_bHitPortals = TRUE;
      cr.cr_bHitTranslucentPortals = TRUE;
    } else if (i % 3 == 1) {
      cr.cr_bHitTranslucentPortals = FALSE;
    }
    Cast(pwo, cr);
  }
  us_iRayGridCheck = iCheckWas;
  US_LOG(SB_TAG " empty-space grid test: %d rays from none round the player (%d polygons of the grid within 60 m): %lu "
    "near something tested on that alone, %lu left out - %lu not as the engine's\n", ct, (INDEX)aiPolys.size(),
    _ctNearCast - ctNearWas, _ctChecked - ctLeftWas, _ctNearWrong + _ctWrong - ctWrongWas);
};

CTString Status(void) {
  CTString strGrid;
  if (_bOk) {
    const double dCells = (double)_an[0] * _an[1] * _an[2];
    strGrid.PrintF("%.0f x %.0f x %.0f m of the level's %.0f x %.0f x %.0f, %d x %d x %d cells of %.2f m, %.2f %% marked "
      "by %d polygons of %d brushes (%.1f a marked cell), %d moving brushes looked at where they are, made in %.1f ms "
      "(%d times); rays from no entity %s", _adMax[0] - _adMin[0], _adMax[1] - _adMin[1], _adMax[2] - _adMin[2], _adWorld[0], _adWorld[1],
      _adWorld[2], _an[0], _an[1], _an[2], _fCell, 100.0 * _ctMarked / dCells, (INDEX)_aPolys.size(), _ctBrushes,
      _ctMarked > 0 ? (double)_aulList.size() / _ctMarked : 0.0, (INDEX)_aMovers.size(), _dBuildMs, _ctBuilds,
      !us_bRayGridNear ? (_bEmptyBrushes ? "cast as ever (a brush with an empty mip: met as a model)" : "told too") :
      (_bEmptyBrushes ? "told too, near something tested on that alone (brushes with an empty mip on each)" :
      "told too, near something tested on that alone"));
  } else {
    strGrid.PrintF("none (%s)", _strWhyNot);
  }
  CTString strCheck = "";
  if (_ctChecked > 0) {
    strCheck.PrintF("; checked by casting them all the same %lu: %lu met something (must be none), %lu ended elsewhere",
      _ctChecked, _ctWrong, _ctPointDiff);
  }
  CTString strNearCheck = "";
  if (_ctNearChecked > 0) {
    strNearCheck.PrintF("; those near something checked by casting them all the same %lu: %lu not as the engine's (must "
      "be none)", _ctNearChecked, _ctNearWrong);
  }
  const ULONG ctLooked = _ctLeftOut + _ctNear + _ctNearMover + _ctChecked + _ctNearCast + _ctNearAborted;
  return CTString(0, "empty-space grid %s: %s; rays asked %lu - left out %lu (%.1f %%), near the world %lu, near a moving "
    "brush %lu, reaching out of its box %lu, not ones it tells %lu; polygons looked at a ray %.1f; from none near "
    "something tested on that alone %lu (the engine's own test on %.1f polygons a ray), given back to the engine %lu, "
    "entities looked for again %lu%s%s",
    us_bRayGrid ? "on" : "off", strGrid.str_String, _ctAsked, _ctLeftOut,
    _ctAsked > 0 ? 100.0 * _ctLeftOut / _ctAsked : 0.0, _ctNear, _ctNearMover, _ctOutside, _ctNotFor,
    ctLooked > 0 ? _dPolysTested / ctLooked : 0.0, _ctNearCast, _ctNearCast > 0 ? _dNearPolys / _ctNearCast : 0.0,
    _ctNearAborted, _ctRescans, strCheck.str_String, strNearCheck.str_String);
};

}; // namespace
