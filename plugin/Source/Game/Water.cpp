/* UltraSam - Sam's bodies of water. See Water.h. */
#include "StdH.h"
#include "Water.h"
#include "Sweep.h"
#include "SBridge.h"
#include <vector>

namespace water {

struct Sector { CBrushSector *pbsc; FLOATaabbox3D box; INDEX iBody; };
static std::vector<Sector> _asc;
static INDEX _ctBodies = 0;
static CWorld *_pwo = NULL;
static CTString _strWorld = "none";
static ULONG _ctAlong = 0, _ctBodiesOf = 0;

// (one one swims in and takes no harm from: water - lava and acid hurt as one swims, ULTRAKILL's current runs through its
// Water alone)
static BOOL IsWater(CWorld *pwo, INDEX iCt) {
  if (pwo == NULL || iCt < 0 || iCt >= pwo->wo_actContentTypes.Count()) return FALSE;
  const CContentType &ct = pwo->wo_actContentTypes[iCt];
  return (ct.ct_ulFlags & CTF_SWIMABLE) && ct.ct_fSwimDamageAmount <= 0.0f;
};

static INDEX Find(INDEX i, std::vector<INDEX> &aiUp) {
  while (aiUp[i] != i) {
    aiUp[i] = aiUp[aiUp[i]];
    i = aiUp[i];
  }
  return i;
};

void Reset(void) {
  _asc.clear();
  _ctBodies = 0;
  _pwo = NULL;
};

void OnWorldLoad(CWorld *pwo) {
  Reset();
  _pwo = pwo;
  _strWorld = pwo != NULL ? pwo->wo_fnmFileName.FileName() : CTString("none");
  if (pwo == NULL) return;
  // (a zoning brush's sectors, its first mip - the ones the engine reads an entity's content from, TestFields)
  FOREACHINDYNAMICARRAY(pwo->wo_baBrushes.ba_abrBrushes, CBrush3D, itbr) {
    if (itbr->br_penEntity == NULL || !(itbr->br_penEntity->en_ulFlags & ENF_ZONING)) continue;
    FOREACHINLIST(CBrushMip, bm_lnInBrush, itbr->br_lhBrushMips, itbm) {
      FOREACHINDYNAMICARRAY(itbm->bm_abscSectors, CBrushSector, itbsc) {
        if ((itbsc->bsc_ulFlags & BSCF_HIDDEN) || !IsWater(pwo, itbsc->GetContentType())) continue;
        Sector s = { &*itbsc, itbsc->bsc_boxBoundingBox, -1 };
        _asc.push_back(s);
      }
      break;
    }
  }
  // the bodies: sectors a portal joins, one
  const INDEX ct = (INDEX)_asc.size();
  std::vector<INDEX> aiUp(ct);
  for (INDEX i = 0; i < ct; i++) aiUp[i] = i;
  for (INDEX i = 0; i < ct; i++) {
    FOREACHINSTATICARRAY(_asc[i].pbsc->bsc_abpoPolygons, CBrushPolygon, itbpo) {
      if (!(itbpo->bpo_ulFlags & BPOF_PORTAL)) continue;
      {FOREACHDSTOFSRC(itbpo->bpo_rsOtherSideSectors, CBrushSector, bsc_rdOtherSidePortals, pbscO)
        for (INDEX j = 0; j < ct; j++) {
          if (_asc[j].pbsc != pbscO) continue;
          const INDEX a = Find(i, aiUp), b = Find(j, aiUp);
          if (a != b) aiUp[a] = b;
        }
      ENDFOR}
    }
  }
  std::vector<INDEX> aiBody(ct, -1);
  for (INDEX i = 0; i < ct; i++) {
    const INDEX r = Find(i, aiUp);
    if (aiBody[r] < 0) aiBody[r] = _ctBodies++;
    _asc[i].iBody = aiBody[r];
  }
  if (ct > 0) {
    US_LOG(SB_TAG " water: %s - %d sectors of water, %d bodies of it\n", _strWorld.str_String, ct, _ctBodies);
  }
};

static BOOL InBox(const FLOATaabbox3D &box, const FLOAT3D &v, FLOAT fGrow) {
  for (INDEX a = 1; a <= 3; a++) {
    if (v(a) < box.Min()(a) - fGrow || v(a) > box.Max()(a) + fGrow) return FALSE;
  }
  return TRUE;
};

INDEX BodyAt(const FLOAT3D &v) {
  for (size_t i = 0; i < _asc.size(); i++) {
    if (!InBox(_asc[i].box, v, 0.01f)) continue;
    if (sweep::InSector(_asc[i].pbsc, v)) return _asc[i].iBody;
  }
  return -1;
};

INDEX BodiesOf(CEntity *pen, INDEX *aiBodies, INDEX ctMax) {
  if (pen == NULL || _asc.empty() || ctMax <= 0) return 0;
  _ctBodiesOf++;
  FLOATaabbox3D box;
  pen->GetBoundingBox(box);
  // (ankle-deep counts - ULTRAKILL's non-trigger collider touching the Water: points up its box's middle, its feet first)
  INDEX ct = 0;
  const FLOAT3D vC = box.Center();
  static const FLOAT afUp[5] = { 0.02f, 0.2f, 0.5f, 0.8f, 0.98f };
  for (INDEX k = 0; k < 5; k++) {
    const FLOAT3D v(vC(1), box.Min()(2) + box.Size()(2) * afUp[k], vC(3));
    const INDEX iB = BodyAt(v);
    if (iB < 0) continue;
    BOOL bHave = FALSE;
    for (INDEX i = 0; i < ct; i++) bHave |= aiBodies[i] == iB;
    if (!bHave && ct < ctMax) aiBodies[ct++] = iB;
  }
  return ct;
};

BOOL Touches(CEntity *pen, INDEX iBody) {
  if (iBody < 0) return FALSE;
  INDEX ai[4];
  const INDEX ct = BodiesOf(pen, ai, 4);
  for (INDEX i = 0; i < ct; i++) if (ai[i] == iBody) return TRUE;
  return FALSE;
};

INDEX Along(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fLen, INDEX *aiBodies, FLOAT *afAt, INDEX ctMax) {
  if (_asc.empty() || ctMax <= 0 || fLen <= 0.0f) return 0;
  _ctAlong++;
  INDEX ct = 0;
  static const FLOAT STEP = 0.2f;   // m along a sector's stretch of it
  for (size_t i = 0; i < _asc.size(); i++) {
    // (its stretch inside the sector's box - the slabs)
    FLOAT t0 = 0.0f, t1 = fLen;
    const FLOATaabbox3D &box = _asc[i].box;
    BOOL bOut = FALSE;
    for (INDEX a = 1; a <= 3 && !bOut; a++) {
      if (Abs(vDir(a)) < 1e-6f) {
        if (vFrom(a) < box.Min()(a) || vFrom(a) > box.Max()(a)) bOut = TRUE;
        continue;
      }
      FLOAT ta = (box.Min()(a) - vFrom(a)) / vDir(a), tb = (box.Max()(a) - vFrom(a)) / vDir(a);
      if (ta > tb) { const FLOAT f = ta; ta = tb; tb = f; }
      t0 = Max(t0, ta);
      t1 = Min(t1, tb);
      if (t0 > t1) bOut = TRUE;
    }
    if (bOut) continue;
    // (the first point of it inside the sector itself)
    FLOAT tIn = -1.0f;
    for (FLOAT t = t0; t <= t1 + 0.001f; t += STEP) {
      const FLOAT tt = Min(t, t1);
      if (sweep::InSector(_asc[i].pbsc, vFrom + vDir * tt)) {
        tIn = tt;
        break;
      }
    }
    if (tIn < 0.0f) continue;
    if (tIn < STEP) tIn = sweep::InSector(_asc[i].pbsc, vFrom) ? 0.0f : tIn;
    // (its body's nearest entry)
    const INDEX iB = _asc[i].iBody;
    BOOL bHave = FALSE;
    for (INDEX k = 0; k < ct; k++) {
      if (aiBodies[k] != iB) continue;
      bHave = TRUE;
      afAt[k] = Min(afAt[k], tIn);
    }
    if (!bHave && ct < ctMax) {
      aiBodies[ct] = iB;
      afAt[ct] = tIn;
      ct++;
    }
  }
  // nearest first
  for (INDEX a = 0; a < ct; a++) {
    for (INDEX b = a + 1; b < ct; b++) {
      if (afAt[b] < afAt[a]) {
        const FLOAT f = afAt[a]; afAt[a] = afAt[b]; afAt[b] = f;
        const INDEX n = aiBodies[a]; aiBodies[a] = aiBodies[b]; aiBodies[b] = n;
      }
    }
  }
  return ct;
};

CTString Status(void) {
  return CTString(0, "water: %s - %d sectors, %d bodies; %u lines along it, %u bodies looked up", _strWorld.str_String,
    (INDEX)_asc.size(), _ctBodies, _ctAlong, _ctBodiesOf);
};

}; // namespace
