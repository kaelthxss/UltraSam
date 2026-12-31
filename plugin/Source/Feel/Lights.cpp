/* UltraSam - ULTRAKILL's flashes of light as Sam's dynamic lights. See Lights.h. */
#include "StdH.h"
#include "Lights.h"
#include "Physics.h"
#include "SBridge.h"
#include "GameTime.h"
#include <vector>

namespace lights {

INDEX us_bLights = TRUE;
INDEX us_bLightsCut = TRUE;

static const FLOAT U = 1.9f / 2.9f;   // m in a unit (D-013)

struct Flashing {
  INDEX iHandle;
  ULONG ulEntity;
  FLOAT afColour[3];
  FLOAT fRange, fIntensity;   // as they are now (u)
  INDEX iFade;
  FLOAT fFade;
  DOUBLE tmEnd, tmLast;   // (as drawn - gametime::Drawn)
  FLOAT fLife;   // (its life again from each Move)
};
static std::vector<Flashing> _afl;
static INDEX _iNext = 1;
static ULONG _ctMade = 0, _ctFailed = 0, _ctSwept = 0;
static CTString _strLast = "none";
static ULONG _ctCut = 0, _ctDropped = 0;
static FLOAT _fCoarsest = 0.0f;
static const char *NAME = "UltraSam light";   // our entities' Name (Light.es's m_strName)
static BOOL _bSweepDue = FALSE;

static DOUBLE Now(void) { return gametime::Drawn(); };

// a whole-number or a floating property set by its name, before Initialize
static void SetProp(CEntity *pen, const char *strName, ULONG ul, FLOAT f) {
  CEntityProperty *pep = pen->PropertyForName(strName);
  if (pep == NULL) return;
  switch (pep->ep_eptType) {
    case CEntityProperty::EPT_COLOR: ENTITYPROPERTY(pen, pep->ep_slOffset, COLOR) = (COLOR)ul; break;
    case CEntityProperty::EPT_RANGE: case CEntityProperty::EPT_FLOAT: ENTITYPROPERTY(pen, pep->ep_slOffset, FLOAT) = f; break;
    case CEntityProperty::EPT_BOOL: case CEntityProperty::EPT_ENUM: case CEntityProperty::EPT_INDEX:
      ENTITYPROPERTY(pen, pep->ep_slOffset, INDEX) = (INDEX)ul; break;
    default: break;
  }
};

// its Name (ours) - set before Initialize; and whether one is ours
static void SetName(CEntity *pen) {
  CEntityProperty *pep = pen->PropertyForName("Name");
  if (pep != NULL && pep->ep_eptType == CEntityProperty::EPT_STRING) ENTITYPROPERTY(pen, pep->ep_slOffset, CTString) = NAME;
};

static BOOL Ours(CEntity *pen) {
  if (pen == NULL || (pen->GetFlags() & ENF_DELETED) || !IsOfClass(pen, "Light")) return FALSE;
  CEntityProperty *pep = pen->PropertyForName("Name");
  return pep != NULL && pep->ep_eptType == CEntityProperty::EPT_STRING &&
    strcmp(ENTITYPROPERTY(pen, pep->ep_slOffset, CTString).str_String, NAME) == 0;
};

// its colour now: ULTRAKILL's times its intensity, full from 2 on
static COLOR ColourNow(const Flashing &fl) {
  const FLOAT f = Clamp(fl.fIntensity / 2.0f, 0.0f, 1.0f);
  return RGBAToColor((UBYTE)(Clamp(fl.afColour[0] * f, 0.0f, 1.0f) * 255.0f), (UBYTE)(Clamp(fl.afColour[1] * f, 0.0f, 1.0f) * 255.0f),
    (UBYTE)(Clamp(fl.afColour[2] * f, 0.0f, 1.0f) * 255.0f), 255);
};

// Sam's shadow maps can be very coarse: Ziggurat's field is one polygon, its texel tens of metres. The engine (CLayerMixer::
// PrepareOneLayerPoint, AddAmbientPoint) counts a texel's distance from the light squared, as a share of the range's, in 32
// bits with 28 for the fraction: from 2.83 ranges on it overflows, and the texel is lit fully by a light it's far from - that
// field blinked to the horizon at each of our shots (measured 2026-12-03: the same +25/+30/+50 at any range from 3 to 9 u).
// A layer's rectangle is cut to the texels nearer than that - a lit one always is; with none left, the layer goes
static void CutFar(CLightSource *pls) {
  if (!us_bLightsCut || pls == NULL || pls->ls_penEntity == NULL) return;
  const FLOAT3D vLight = pls->ls_penEntity->GetPlacement().pl_PositionVector;
  const FLOAT fR2 = pls->ls_rFallOff * pls->ls_rFallOff;
  static CSymbolPtr symDynamic;
  if (!symDynamic.Exists()) symDynamic.Find("shd_iDynamicSize");
  const INDEX iSize = symDynamic.Exists() ? Clamp(symDynamic.GetIndex(), 3L, 8L) : 8;
  FORDELETELIST(CBrushShadowLayer, bsl_lnInLightSource, pls->ls_lhLayers, itbsl) {
    CBrushShadowLayer &bsl = *itbsl;
    CBrushShadowMap &bsm = *bsl.bsl_pbsmShadowMap;
    CBrushPolygon &bpo = *bsm.GetBrushPolygon();
    // (the finest level the dynamic lights are mixed at - CShadowMap::UpdateDynamicLayers)
    INDEX iLevel = bsm.sm_iFirstCachedMipLevel < 31 ? bsm.sm_iFirstCachedMipLevel : bsm.sm_iFirstMipLevel;
    for (DOUBLE d = (DOUBLE)(bsm.sm_mexWidth >> iLevel) * (DOUBLE)(bsm.sm_mexHeight >> iLevel); d > (DOUBLE)(1L << (2 * iSize)); d *= 0.25) iLevel++;
    const INDEX iShift = iLevel - bsm.sm_iFirstMipLevel;
    if (iShift < 0 || iLevel > 30) continue;
    const FLOAT fTexel = (FLOAT)(1L << iLevel) / 1024.0f;   // m
    _fCoarsest = Max(_fCoarsest, fTexel);
    // (the point of the plane the light is over, in this level's texels - as CBrushShadowMap::FindLightRectangle finds it)
    const FLOATplane3D &pl = bpo.bpo_pbplPlane->bpl_plAbsolute;
    const FLOAT fH = pl.PointDistance(vLight);
    CEntity *penBrush = bpo.bpo_pbscSector->bsc_pbmBrushMip->bm_pbrBrush->br_penEntity;
    if (penBrush == NULL) continue;
    const FLOAT3D vHot = (pl.ProjectPoint(vLight) - penBrush->GetPlacement().pl_PositionVector) * !penBrush->en_mRotation;
    MEX2D vmexHot;
    bpo.bpo_mdShadow.GetTextureCoordinates(bpo.bpo_pbplPlane->bpl_pwplWorking->wpl_mvRelative, vHot, vmexHot);
    const FLOAT fU = (FLOAT)(vmexHot(1) + bsm.sm_mexOffsetX) / (FLOAT)(1L << iLevel) - 0.5f;
    const FLOAT fV = (FLOAT)(vmexHot(2) + bsm.sm_mexOffsetY) / (FLOAT)(1L << iLevel) - 0.5f;
    // (2.74 ranges at a corner, 1.8 and more along a side - a lit texel is within 1)
    const FLOAT fFar = Sqrt(Max((7.5f * fR2 - fH * fH) * 0.5f, 0.0f)) / fTexel;
    const PIX pixU0 = bsl.bsl_pixMinU >> iShift, pixU1 = pixU0 + (bsl.bsl_pixSizeU >> iShift);
    const PIX pixV0 = bsl.bsl_pixMinV >> iShift, pixV1 = pixV0 + (bsl.bsl_pixSizeV >> iShift);
    if (pixU1 <= pixU0 || pixV1 <= pixV0) continue;   // (nothing lit at this level as it is)
    const PIX pixCutU0 = Max(pixU0, (PIX)ceil(fU - fFar)), pixCutU1 = Min(pixU1, (PIX)floor(fU + fFar) + 1);
    const PIX pixCutV0 = Max(pixV0, (PIX)ceil(fV - fFar)), pixCutV1 = Min(pixV1, (PIX)floor(fV + fFar) + 1);
    if (pixCutU0 == pixU0 && pixCutU1 == pixU1 && pixCutV0 == pixV0 && pixCutV1 == pixV1) continue;
    bsm.Invalidate(TRUE);
    if (pixCutU1 <= pixCutU0 || pixCutV1 <= pixCutV0) {
      delete &bsl;
      _ctDropped++;
      continue;
    }
    bsl.bsl_pixMinU = pixCutU0 << iShift;
    bsl.bsl_pixMinV = pixCutV0 << iShift;
    bsl.bsl_pixSizeU = (pixCutU1 - pixCutU0) << iShift;
    bsl.bsl_pixSizeV = (pixCutV1 - pixCutV0) << iShift;
    _ctCut++;
  }
};

// the light source as it is now
static void Apply(CEntity *pen, const Flashing &fl) {
  CLightSource *pls = pen->GetLightSource();
  if (pls == NULL) return;
  CLightSource lsNew;
  // (as Sam's projectiles light up: dynamic, not kept in the shadow maps)
  lsNew.ls_ulFlags = LSF_NONPERSISTENT | LSF_DYNAMIC;
  lsNew.ls_rFallOff = Max(fl.fRange * U, 0.01f);
  lsNew.ls_rHotSpot = lsNew.ls_rFallOff / 3.0f;
  lsNew.ls_fNearClipDistance = 0.1f;
  lsNew.ls_fFarClipDistance = 0.01f;
  lsNew.ls_colColor = ColourNow(fl);
  lsNew.ls_colAmbient = C_BLACK;
  lsNew.ls_ubLightAnimationObject = 0;
  lsNew.ls_ubPolygonalMask = 0;
  lsNew.ls_plftLensFlare = NULL;
  lsNew.ls_paoLightAnimation = NULL;
  lsNew.ls_paoAmbientLightAnimation = NULL;
  pls->SetLightSource(lsNew);
  CutFar(pls);
};

INDEX Flash(const FLOAT3D &vAt, FLOAT r, FLOAT g, FLOAT b, FLOAT fRange, FLOAT fIntensity, INDEX iFade, FLOAT fFade,
  FLOAT fLife) {
  CWorld *pwo = IWorld::GetWorld();
  if (!us_bLights || pwo == NULL || !_pNetwork->IsServer()) return 0;
  // (no more than 16 at once: the oldest goes)
  if (_afl.size() >= 16) Kill(_afl[0].iHandle);
  Flashing fl;
  fl.iHandle = _iNext++;
  fl.afColour[0] = r; fl.afColour[1] = g; fl.afColour[2] = b;
  fl.fRange = fRange;
  fl.fIntensity = fIntensity;
  fl.iFade = iFade;
  fl.fFade = fFade;
  fl.tmLast = Now();
  fl.tmEnd = fl.tmLast + fLife;
  fl.fLife = fLife;
  CEntity *pen = NULL;
  try {
    pen = pwo->CreateEntity_t(CPlacement3D(vAt, ANGLE3D(0, 0, 0)), CTString("Classes\\Light.ecl"));
  } catch (char *strError) {
    _ctFailed++;
    _strLast.PrintF("not made: %s", strError);
    return 0;
  }
  SetProp(pen, "Type", 0, 0.0f);             // LT_POINT
  SetProp(pen, "Dynamic", 1, 0.0f);
  SetProp(pen, "Color", ColourNow(fl), 0.0f);
  SetProp(pen, "Fall-off", 0, fRange * U);
  SetProp(pen, "Hot-spot", 0, fRange * U / 3.0f);
  SetName(pen);
  pen->Initialize();
  CutFar(pen->GetLightSource());
  fl.ulEntity = pen->en_ulID;
  _afl.push_back(fl);
  _ctMade++;
  INDEX ctLayers = 0;
  if (pen->GetLightSource() != NULL) ctLayers = pen->GetLightSource()->ls_lhLayers.Count();
  _strLast.PrintF("range %.1f u, intensity %.1f, colour %.2f %.2f %.2f, on %d polygons", fRange, fIntensity, r, g, b, ctLayers);
  return fl.iHandle;
};

static Flashing *Find(INDEX iHandle) {
  for (size_t i = 0; i < _afl.size(); i++) if (_afl[i].iHandle == iHandle) return &_afl[i];
  return NULL;
};

void Move(INDEX iHandle, const FLOAT3D &vAt) {
  Flashing *pfl = Find(iHandle);
  if (pfl == NULL) return;
  CEntity *pen = physics::FindEntity(pfl->ulEntity);
  if (pen != NULL) {
    pen->Teleport(CPlacement3D(vAt, ANGLE3D(0, 0, 0)), FALSE);
    CutFar(pen->GetLightSource());
  }
  // (kept on: its life from now again - the zapper's orb's light had gone out 0.3 s into its 5 s charge)
  pfl->tmEnd = Now() + pfl->fLife;
};

void SetRange(INDEX iHandle, FLOAT fRange) {
  Flashing *pfl = Find(iHandle);
  if (pfl == NULL || Abs(pfl->fRange - fRange) < 0.01f) return;
  pfl->fRange = fRange;
  CEntity *pen = physics::FindEntity(pfl->ulEntity);
  if (pen != NULL) Apply(pen, *pfl);
};

void Kill(INDEX iHandle) {
  for (size_t i = 0; i < _afl.size(); i++) {
    if (_afl[i].iHandle != iHandle) continue;
    CEntity *pen = physics::FindEntity(_afl[i].ulEntity);
    if (pen != NULL && !(pen->GetFlags() & ENF_DELETED)) pen->Destroy();
    _afl.erase(_afl.begin() + i);
    return;
  }
};

BOOL Alive(INDEX iHandle) { return Find(iHandle) != NULL; };

// ours a loaded save brought back - nobody keeps them now: put out
static void Sweep(void) {
  _bSweepDue = FALSE;
  CWorld *pwo = IWorld::GetWorld();
  if (pwo == NULL || !_pNetwork->IsServer()) return;
  CDynamicContainer<CEntity> cenOut;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    CEntity *pen = iten;
    if (!Ours(pen)) continue;
    BOOL bKept = FALSE;
    for (size_t i = 0; i < _afl.size(); i++) if (_afl[i].ulEntity == pen->en_ulID) bKept = TRUE;
    if (!bKept) cenOut.Add(pen);
  }
  FOREACHINDYNAMICCONTAINER(cenOut, CEntity, itenOut) {
    itenOut->Destroy();
    _ctSwept++;
  }
};

void OnFrame(void) {
  if (_bSweepDue) Sweep();
  if (_afl.empty()) return;
  const DOUBLE tmNow = Now();
  for (INDEX i = (INDEX)_afl.size() - 1; i >= 0; i--) {
    Flashing &fl = _afl[i];
    const FLOAT dt = Clamp((FLOAT)(tmNow - fl.tmLast), 0.0f, 0.1f);
    fl.tmLast = tmNow;
    if (fl.iFade == F_RANGE) fl.fRange -= fl.fFade * dt;
    if (fl.iFade == F_INTENSITY) fl.fIntensity -= fl.fFade * dt;
    CEntity *pen = physics::FindEntity(fl.ulEntity);
    // (gone: faded out, its life over, or its entity gone - a world changed - or the time went back)
    if (pen == NULL || fl.fRange <= 0.0f || fl.fIntensity <= 0.0f || tmNow >= fl.tmEnd || tmNow < fl.tmEnd - 30.0f) {
      Kill(fl.iHandle);
      continue;
    }
    Apply(pen, fl);
  }
};

void Reset(void) {
  _afl.clear();
  _bSweepDue = TRUE;
};

CTString Status(void) {
  return CTString(0, "lights %s: %d now, %u made (%u failed), %u left by saves put out; far texels: %u cut, %u polygons dropped, "
    "the coarsest texel %.1f m; last: %s", us_bLights ? "on" : "off", (INDEX)_afl.size(), _ctMade, _ctFailed, _ctSwept,
    _ctCut, _ctDropped, _fCoarsest, _strLast.str_String);
};

}; // namespace
