/* UltraSam - Sam's desert heat off. See Heat.h. */
#include "StdH.h"
#include "Heat.h"
#include "Player.h"
#include "Physics.h"
#include "SBridge.h"
#include "Sweep.h"

namespace heat {

INDEX us_bNoHeat = TRUE;

static INDEX _ctTypes = 0, _ctOff = 0, _ctSectors = 0;
static FLOAT _fAmount = 0.0f, _fDelay = 0.0f, _fEvery = 0.0f;   // (Sam's own, as the world had it)
static CTString _strWorld = "none", _strLast = "none";

static BOOL IsHeat(CWorld *pwo, INDEX iCt) {
  return pwo != NULL && iCt >= 0 && iCt < pwo->wo_actContentTypes.Count() &&
    pwo->wo_actContentTypes[iCt].ct_iSwimDamageType == DMT_HEAT;
};

// (a sector the engine reads the content of: a zoning brush's, its first mip - TestFields goes by the sectors an entity is
// in, a zoning brush's alone)
static BOOL Zoning(CBrush3D &br) {
  return br.br_penEntity != NULL && (br.br_penEntity->en_ulFlags & ENF_ZONING);
};

void OnWorldLoad(CWorld *pwo) {
  _ctTypes = _ctOff = _ctSectors = 0;
  _strWorld = pwo != NULL ? pwo->wo_fnmFileName.FileName() : CTString("none");
  if (pwo == NULL) return;
  CStaticArray<CContentType> &act = pwo->wo_actContentTypes;
  for (INDEX i = 0; i < act.Count(); i++) {
    CContentType &ct = act[i];
    if (ct.ct_iSwimDamageType != DMT_HEAT) continue;
    _ctTypes++;
    // (a save's load in the same world: taken away already - Sam's numbers as they were kept)
    if (ct.ct_fSwimDamageAmount > 0.0f) {
      _fAmount = ct.ct_fSwimDamageAmount;
      _fDelay = ct.ct_tmSwimDamageDelay;
      _fEvery = ct.ct_tmSwimDamageFrequency;
      if (!us_bNoHeat) continue;
      ct.ct_fSwimDamageAmount = 0.0f;
    }
    _ctOff++;
  }
  // its sectors (where it is - the log, the tests)
  CTString strBoxes = "";
  FOREACHINDYNAMICARRAY(pwo->wo_baBrushes.ba_abrBrushes, CBrush3D, itbr) {
    if (!Zoning(*itbr)) continue;
    FOREACHINLIST(CBrushMip, bm_lnInBrush, itbr->br_lhBrushMips, itbm) {
      FOREACHINDYNAMICARRAY(itbm->bm_abscSectors, CBrushSector, itbsc) {
        if (!IsHeat(pwo, itbsc->GetContentType())) continue;
        _ctSectors++;
        if (_ctSectors > 4) continue;
        const FLOATaabbox3D &box = itbsc->bsc_boxBoundingBox;
        strBoxes += CTString(0, "%s x %.0f..%.0f, y %.0f..%.0f, z %.0f..%.0f", _ctSectors > 1 ? ";" : "", box.Min()(1),
          box.Max()(1), box.Min()(2), box.Max()(2), box.Min()(3), box.Max()(3));
      }
      break;   // (its first mip: the full one)
    }
  }
  if (_ctSectors > 0) {
    US_LOG(SB_TAG " heat: %s - %d sectors of desert heat (%s%s); its damage %s\n", _strWorld.str_String, _ctSectors,
      strBoxes.str_String, _ctSectors > 4 ? "; ..." : "", _ctOff == _ctTypes ? "taken away" : "Sam's, kept (us_bNoHeat 0)");
  }
};

void GoHeat(CEntity *pen) {
  if (pen == NULL) return;
  CWorld *pwo = pen->GetWorld();
  const FLOAT3D v0 = pen->GetPlacement().pl_PositionVector;
  FLOAT fBest = 1e9f;
  FLOAT3D vAt(0, 0, 0);
  INDEX ctSectors = 0, ctFloors = 0;
  FOREACHINDYNAMICARRAY(pwo->wo_baBrushes.ba_abrBrushes, CBrush3D, itbr) {
    if (!Zoning(*itbr)) continue;
    FOREACHINLIST(CBrushMip, bm_lnInBrush, itbr->br_lhBrushMips, itbm) {
      FOREACHINDYNAMICARRAY(itbm->bm_abscSectors, CBrushSector, itbsc) {
        if (!IsHeat(pwo, itbsc->GetContentType())) continue;
        ctSectors++;
        // (a grid over its box, 24 x 24 at most: down from its top to the floor under each point; a floor whose point
        // 1 m over it is in this sector)
        const FLOATaabbox3D &box = itbsc->bsc_boxBoundingBox;
        const FLOAT fStepX = Max(box.Size()(1) / 24.0f, 2.0f), fStepZ = Max(box.Size()(3) / 24.0f, 2.0f);
        for (FLOAT x = box.Min()(1) + fStepX * 0.5f; x < box.Max()(1); x += fStepX) {
          for (FLOAT z = box.Min()(3) + fStepZ * 0.5f; z < box.Max()(3); z += fStepZ) {
            CCastRay cr(pen, FLOAT3D(x, box.Max()(2) - 0.1f, z), FLOAT3D(x, box.Min()(2) - 50.0f, z));
            cr.cr_ttHitModels = CCastRay::TT_NONE;
            cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
            cr.cr_bPhysical = TRUE;
            pwo->CastRay(cr);
            if (cr.cr_penHit == NULL) continue;
            const FLOAT3D vFeet = cr.cr_vHit + FLOAT3D(0, 0.05f, 0);
            if (!sweep::InSector(&*itbsc, vFeet + FLOAT3D(0, 1.0f, 0))) continue;
            ctFloors++;
            const FLOAT f = (vFeet - v0).Length();
            if (f < fBest) {
              fBest = f;
              vAt = vFeet;
            }
          }
        }
      }
      break;   // (its first mip: the full one)
    }
  }
  if (fBest >= 1e8f) {
    _strLast.PrintF("no floor in the heat (%d sectors of it)", ctSectors);
    US_LOG(SB_TAG " heat: %s\n", _strLast.str_String);
    return;
  }
  ((CPlayerEntity *)pen)->en_plViewpoint.pl_OrientationAngle = ANGLE3D(0, 0, 0);
  const FLOAT3D vStill(0, 0, 0);
  physics::PlaceNow(pen, CPlacement3D(vAt, ANGLE3D(0, 0, 0)), &vStill);
  _strLast.PrintF("put in it at %.2f %.2f %.2f, %.0f m off (%d floors in %d sectors)", vAt(1), vAt(2), vAt(3), fBest,
    ctFloors, ctSectors);
  US_LOG(SB_TAG " heat: %s\n", _strLast.str_String);
};

CTString Status(void) {
  CEntity *pen = player::Local();
  CWorld *pwo = pen != NULL ? pen->GetWorld() : NULL;
  CTString strIn = "no player";
  if (pwo != NULL) {
    const INDEX iDn = ((CMovableEntity *)pen)->en_iDnContent, iUp = ((CMovableEntity *)pen)->en_iUpContent;
    const BOOL bIn = IsHeat(pwo, iDn) || IsHeat(pwo, iUp);
    strIn.PrintF("%s (contents %d / %d)", bIn ? "yes" : "no", iDn, iUp);
  }
  return CTString(0, "heat %s: %s - %d content types of it, %d without damage (Sam's %.0f every %.1f s after %.0f s); %d "
    "sectors of it; the player in it now: %s; last: %s", us_bNoHeat ? "off" : "Sam's", _strWorld.str_String, _ctTypes,
    _ctOff, _fAmount, _fEvery, _fDelay, _ctSectors, strIn.str_String, _strLast.str_String);
};

}; // namespace
