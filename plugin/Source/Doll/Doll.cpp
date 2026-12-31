/* UltraSam - the doll spike (D-022). See Doll.h. */
#include "StdH.h"
#include "Doll.h"
#include "Player.h"
#include "SBridge.h"

#include <Engine/Models/RenderModel.h>
#include <stdio.h>

namespace doll {

INDEX us_bDollLight = TRUE;
INDEX us_bDollPicture = TRUE;
FLOAT us_fDollBounce = 0.6f;
INDEX us_iDollDebug = 0;
FLOAT us_fDollNear = 0.0f;

// ModelHolder2 (class 210) and Light (200) properties, the same in TFE and TSE (as SeriousBridge's blocks)
static ULONG MH(ULONG ul) { return (210UL << 8) | ul; };
enum { MH_MODEL = 1, MH_STRETCHALL = 3, MH_NAME = 7, MH_COLLIDING = 8, MH_SHADOWS = 11, MH_ACTIVE = 26 };
static ULONG LI(ULONG ul) { return (200UL << 8) | ul; };
enum { LI_FALLOFF = 1, LI_COLOR = 2, LI_HOTSPOT = 4, LI_TYPE = 8, LI_NAME = 11, LI_DYNAMIC = 26 };

static const FLOAT SIZE = 0.4f;   // m: the body's box (the collision box model is a 1 m cube from its origin)

static CEntityPointer _penBody, _penLight;
static BOOL _bOn = FALSE;
static FLOAT3D _vPos(0, 0, 0), _vVel(0, 0, 0);   // m, m/s: its middle
static FLOAT _fSpin = 0.0f;
static ULONG _ctBounces = 0, _ctHits = 0, _ctMisses = 0, _ctDrawn = 0;
static CModelObject *_pmo = NULL;
static BOOL _bModelTried = FALSE;
// seen: of the pixels around its middle on the screen, how many its picture changed in the last frame (-1: off screen)
static const INDEX SEEN_SIDE = 5;
static const FLOAT WORLD_DEPTH = 0.9f;   // of the depth buffer the world takes when it has a sky
static INDEX _ctSeen = -1;
static FLOAT _fNearUsed = 0.0f;

static CEntity *Create(const CPlacement3D &pl, const char *strClass) {
  try {
    return IWorld::GetWorld()->CreateEntity_t(pl, CTString(strClass));
  } catch (char *strError) {
    CPrintF(SB_TAG " doll: %s: %s\n", strClass, strError);
    return NULL;
  }
};

void Remove(void) {
  if (_penBody != NULL && !(_penBody->GetFlags() & ENF_DELETED)) _penBody->Destroy();
  if (_penLight != NULL && !(_penLight->GetFlags() & ENF_DELETED)) _penLight->Destroy();
  _penBody = NULL;
  _penLight = NULL;
  _bOn = FALSE;
};

// the body's placement for its middle at v (the box is from its origin)
static CPlacement3D BodyAt(const FLOAT3D &v) {
  return CPlacement3D(v - FLOAT3D(SIZE, SIZE, SIZE) * 0.5f, ANGLE3D(0, 0, 0));
};

static BOOL Make(const FLOAT3D &vPos, const FLOAT3D &vVel) {
  Remove();
  CEntity *pen = Create(BodyAt(vPos), "Classes\\ModelHolder2.ecl");
  if (pen == NULL) return FALSE;
  CTFileName *pfnm = (CTFileName *)player::Prop(pen, MH(MH_MODEL));
  BOOL *pbColliding = (BOOL *)player::Prop(pen, MH(MH_COLLIDING));
  BOOL *pbActive = (BOOL *)player::Prop(pen, MH(MH_ACTIVE));
  FLOAT *pfStretch = (FLOAT *)player::Prop(pen, MH(MH_STRETCHALL));
  CTString *pstrName = (CTString *)player::Prop(pen, MH(MH_NAME));
  INDEX *piShadows = (INDEX *)player::Prop(pen, MH(MH_SHADOWS));
  if (pfnm == NULL || pbColliding == NULL || pbActive == NULL || pfStretch == NULL) {
    pen->Destroy();
    return FALSE;
  }
  *pfnm = CTFILENAME("Models\\Editor\\CollisionBox.mdl");
  *pbColliding = TRUE;
  *pbActive = TRUE;     // (TSE's ModelHolder2 collides only active; rays skip editor models outside the editor)
  *pfStretch = SIZE;
  if (pstrName != NULL) *pstrName = SB_NAME " doll";
  if (piShadows != NULL) *piShadows = 0;
  pen->Initialize();
  if (pen->GetModelObject() != NULL) pen->GetModelObject()->mo_ColorMask = 0;   // the body unseen
  _penBody = pen;
  if (us_bDollLight) {
    CEntity *penL = Create(CPlacement3D(vPos, ANGLE3D(0, 0, 0)), "Classes\\Light.ecl");
    if (penL != NULL) {
      COLOR *pcol = (COLOR *)player::Prop(penL, LI(LI_COLOR));
      FLOAT *pfFall = (FLOAT *)player::Prop(penL, LI(LI_FALLOFF));
      FLOAT *pfHot = (FLOAT *)player::Prop(penL, LI(LI_HOTSPOT));
      INDEX *piType = (INDEX *)player::Prop(penL, LI(LI_TYPE));
      BOOL *pbDyn = (BOOL *)player::Prop(penL, LI(LI_DYNAMIC));
      CTString *pstrL = (CTString *)player::Prop(penL, LI(LI_NAME));
      if (pcol != NULL) *pcol = 0xFFB040FF;   // a coin's warm light [check: per arsenal thing]
      if (pfFall != NULL) *pfFall = 8.0f;
      if (pfHot != NULL) *pfHot = 2.0f;
      if (piType != NULL) *piType = 0;        // LT_POINT
      if (pbDyn != NULL) *pbDyn = TRUE;
      if (pstrL != NULL) *pstrL = SB_NAME " doll light";
      penL->Initialize();
      _penLight = penL;
    }
  }
  _vPos = vPos;
  _vVel = vVel;
  _bOn = TRUE;
  return TRUE;
};

static void Eye(CEntity *pen, FLOAT3D &vEye, FLOAT3D &vDir) {
  const CPlacement3D plView = IWorld::GetViewpoint((CPlayerEntity *)pen, FALSE);
  vEye = plView.pl_PositionVector;
  AnglesToDirectionVector(plView.pl_OrientationAngle, vDir);
};

void Spawn(CEntity *pen, const char *strArgs) {
  if (pen == NULL) return;
  FLOAT fSpeed = 15.0f, fUp = 5.0f;
  sscanf(strArgs, "%f %f", &fSpeed, &fUp);
  FLOAT3D vEye, vDir;
  Eye(pen, vEye, vDir);
  const FLOAT3D vUp = -((CMovableEntity *)pen)->en_vGravityDir;
  const BOOL bOk = Make(vEye + vDir * 1.5f, vDir * fSpeed + vUp * fUp);
  US_LOG(SB_TAG " doll: %s\n", bOk ? "thrown" : "FAILED");
};

void Place(CEntity *pen, const char *strArgs) {
  FLOAT x = 0, y = 0, z = 0;
  if (sscanf(strArgs, "%f %f %f", &x, &y, &z) < 3) return;
  const BOOL bOk = Make(FLOAT3D(x, y, z), FLOAT3D(0, 0, 0));
  // (held where it is: no gravity until thrown)
  _vVel = FLOAT3D(0, 0, 0);
  US_LOG(SB_TAG " doll: %s at %.2f %.2f %.2f\n", bOk ? "placed" : "FAILED", x, y, z);
};

void Shoot(CEntity *pen) {
  if (pen == NULL) return;
  FLOAT3D vEye, vDir;
  Eye(pen, vEye, vDir);
  CCastRay cr(pen, vEye, vEye + vDir * 200.0f);
  cr.cr_ttHitModels = CCastRay::TT_COLLISIONBOX;
  cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
  cr.cr_bPhysical = FALSE;
  pen->GetWorld()->CastRay(cr);
  const BOOL bHit = _penBody != NULL && cr.cr_penHit == (CEntity *)_penBody;
  if (bHit) _ctHits++; else _ctMisses++;
  US_LOG(SB_TAG " doll shot: %s (%s at %.2f m)\n", bHit ? "HIT" : "missed",
    cr.cr_penHit != NULL ? cr.cr_penHit->GetClass()->ec_pdecDLLClass->dec_strName : "nothing", cr.cr_fHitDistance);
};

void OnStep(void) {
  if (!_bOn || _penBody == NULL || (_penBody->GetFlags() & ENF_DELETED)) {
    _bOn = FALSE;
    return;
  }
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT3D vUp = FLOAT3D(0, 1, 0);
  // still: held until thrown
  if (_vVel.Length() > 0.0001f || _vVel(2) != 0.0f) {
    // ours: gravity (V1's world's 40 u/s2), the move this tick, a bounce off what it meets on the way (rays)
    _vVel -= vUp * (40.0f * (1.9f / 2.9f) * dt);
    FLOAT3D vTo = _vPos + _vVel * dt;
    CCastRay cr(_penBody, _vPos, vTo);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
    cr.cr_bPhysical = TRUE;
    _penBody->GetWorld()->CastRay(cr);
    if (cr.cr_penHit != NULL && cr.cr_pbpoBrushPolygon != NULL) {
      const FLOAT3D vN = FLOAT3D(cr.cr_pbpoBrushPolygon->bpo_pbplPlane->bpl_plAbsolute);
      const FLOAT3D vDir = (vTo - _vPos).SafeNormalize();
      // off it: the part into the surface turned back and cut, the rest kept
      const FLOAT fIn = _vVel % vN;
      if (fIn < 0.0f) _vVel -= vN * (fIn * (1.0f + us_fDollBounce));
      vTo = _vPos + vDir * Max(cr.cr_fHitDistance - SIZE * 0.5f, 0.0f) + vN * 0.01f;
      // (a bounce only when it comes in fast; slower, on a floor, it slides along it, losing speed - and rests)
      if (fIn < -1.0f) _ctBounces++;
      if (vN % vUp > 0.7f && fIn > -2.0f) {
        _vVel -= vN * (_vVel % vN);
        _vVel *= 0.8f;
        if (_vVel.Length() < 0.3f) _vVel = FLOAT3D(0, 0, 0);
      }
    }
    _vPos = vTo;
    _fSpin += 360.0f * dt;
  }
  _penBody->SetPlacement(BodyAt(_vPos));
  if (_penLight != NULL && !(_penLight->GetFlags() & ENF_DELETED)) {
    _penLight->SetPlacement(CPlacement3D(_vPos, ANGLE3D(0, 0, 0)));
  }
};

// (debugging, us_iDollDebug 3, once: the world's depth against the distance - rows below the middle of the view,
// level, over flat ground: a row's distance from the eyes' height and the projection)
typedef void (WINAPI *GLREADPX)(int, int, int, int, unsigned int, unsigned int, void *);
static GLREADPX GlReadPixels(void) {
  static GLREADPX pgl = (GLREADPX)GetProcAddress(GetModuleHandleA("opengl32.dll"), "glReadPixels");
  return pgl;
};

static void DepthProbe(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (!apr.IsPerspective() || GlReadPixels() == NULL) return;
  CPerspectiveProjection3D &ppr = *((CPerspectiveProjection3D *)(CProjection3D *)apr);
  const FLOAT3D vEye = apr->pr_vViewerPosition;
  CCastRay cr(penViewer, vEye, vEye + FLOAT3D(0, -50.0f, 0));
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
  cr.cr_bPhysical = TRUE;
  wo.CastRay(cr);
  const FLOAT fH = cr.cr_fHitDistance;
  const FLOAT fCX = apr->pr_ScreenCenter(1), fCY = apr->pr_ScreenCenter(2);
  const FLOAT fRatio = Abs(ppr.ppr_PerspectiveRatios(2));
  US_LOG(SB_TAG " depth probe: eyes %.3f m over the floor, centre %.1f %.1f, ratio %.2f, near %g, far %g\n", fH,
    fCX, fCY, fRatio, apr->pr_NearClipDistance, apr->pr_FarClipDistance);
  for (INDEX iDY = 8; fCY + iDY < pdp->GetHeight() - 1; iDY *= 2) {
    float fDepth = -1;
    GlReadPixels()(pdp->dp_MinI + (PIX)fCX, pdp->dp_Raster->ra_Height - 1 - (pdp->dp_MinJ + (PIX)fCY + iDY), 1, 1,
      0x1902, 0x1406, &fDepth);
    US_LOG(SB_TAG " depth probe: row +%d, distance %.3f m, depth %.6f\n", iDY, fH * fRatio / iDY, fDepth);
  }
};

// (the spike's measure of its light, the picture off: the world's mean brightness around its middle on the screen)
static const INDEX LIT_SIDE = 15;
static FLOAT _fLit = -1.0f;

static void MeasureLight(CAnyProjection3D &apr, CDrawPort *pdp) {
  _fLit = -1.0f;
  if (GlReadPixels() == NULL) return;
  CAnyProjection3D aprLit = apr;
  aprLit->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprLit->Prepare();
  FLOAT3D vScreen;
  aprLit->ProjectCoordinate(_vPos, vScreen);
  if (vScreen(3) >= 0.0f || vScreen(1) < LIT_SIDE || vScreen(1) >= pdp->GetWidth() - LIT_SIDE
   || vScreen(2) < LIT_SIDE || vScreen(2) >= pdp->GetHeight() - LIT_SIDE) return;
  const PIX pixI = pdp->dp_MinI + (PIX)vScreen(1);
  const PIX pixJ = pdp->dp_Raster->ra_Height - 1 - (pdp->dp_MinJ + pdp->GetHeight() - (PIX)vScreen(2));
  UBYTE aub[LIT_SIDE * LIT_SIDE * 4];
  GlReadPixels()(pixI - LIT_SIDE / 2, pixJ - LIT_SIDE / 2, LIT_SIDE, LIT_SIDE, 0x1908, 0x1401, aub);
  INDEX iSum = 0;
  for (INDEX i = 0; i < LIT_SIDE * LIT_SIDE; i++) iSum += aub[i * 4] + aub[i * 4 + 1] + aub[i * 4 + 2];
  _fLit = iSum / (3.0f * LIT_SIDE * LIT_SIDE);
};

void OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (us_iDollDebug == 3 && pdp != NULL) {
    us_iDollDebug = 0;
    DepthProbe(wo, penViewer, apr, pdp);
  }
  if (_bOn && !us_bDollPicture && pdp != NULL) MeasureLight(apr, pdp);
  if (!_bOn || !us_bDollPicture || pdp == NULL) {
    _ctSeen = -1;
    return;
  }
  if (!_bModelTried) {
    _bModelTried = TRUE;
    _pmo = new CModelObject;
    try {
      _pmo->SetData_t(CTFILENAME("Models\\Weapons\\GrenadeLauncher\\Grenade\\Grenade.mdl"));
      _pmo->mo_toTexture.SetData_t(CTFILENAME("Models\\Weapons\\GrenadeLauncher\\Grenade\\Grenade.tex"));
      _pmo->StretchModel(FLOAT3D(3.0f, 3.0f, 3.0f));   // (seen from afar in the spike)
    } catch (char *strError) {
      CPrintF(SB_TAG " doll picture: %s\n", strError);
      delete _pmo;
      _pmo = NULL;
    }
  }
  if (_pmo == NULL) return;
  // Sam's model renderer in the very view his world was just drawn in: his depth buffer still holds the world. (A copy
  // of the view, its object placement back at the world's origin: the world's own rendering leaves it at whatever it
  // drew last - so the picture went somewhere unseen.)
  CAnyProjection3D aprDoll = apr;
  aprDoll->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  static BOOL bLogged = FALSE;
  if (!bLogged) {
    bLogged = TRUE;
    US_LOG(SB_TAG " doll view: near %g, far %g, depth buffer %g..%g\n", aprDoll->pr_NearClipDistance,
      aprDoll->pr_FarClipDistance, aprDoll->pr_fDepthBufferNear, aprDoll->pr_fDepthBufferFar);
  }
  // (debugging, us_iDollDebug 2: the depth buffer's whole range)
  if (us_iDollDebug == 2) {
    aprDoll->DepthBufferNearL() = 0.0f;
    aprDoll->DepthBufferFarL() = 1.0f;
  }
  // the depth as the world's: with a sky (a background viewer) Sam draws the world into the depth buffer's first 0.9
  // and the sky behind it (measured, 2026-10-19: the horizon at 0.8996, the sky at 0.9992; the projection given here
  // says 0..1) - the picture at the view's own near clip into the same 0.9
  // (with no sky too: the Tomb of Ramses measured 0.823 for a floor 2.19 m off, its world in 0.9 as well)
  if (us_iDollDebug != 2) {
    aprDoll->DepthBufferFarL() = aprDoll->pr_fDepthBufferNear + (aprDoll->pr_fDepthBufferFar - aprDoll->pr_fDepthBufferNear) * WORLD_DEPTH;
  }
  if (us_fDollNear > 0.0f) aprDoll->FrontClipDistanceL() = us_fDollNear;
  _fNearUsed = aprDoll->pr_NearClipDistance;
  aprDoll->Prepare();
  BeginModelRenderingView(aprDoll, pdp);
  CRenderModel rm;
  rm.SetObjectPlacement(CPlacement3D(_vPos, ANGLE3D(_fSpin, 0, 0)));
  // lit by itself (D-022: the picture shines on its own; the real light on the world is the body's)
  rm.rm_vLightDirection = FLOAT3D(0.3f, -1.0f, 0.2f).SafeNormalize();
  rm.rm_colLight = 0xFFFFFFFF;
  rm.rm_colAmbient = 0xB0B0B0FF;
  _pmo->SetupModelRendering(rm);
  // (debugging, us_iDollDebug 1: no depth test - raw GL around it, put back right after)
  typedef void (WINAPI *GLCAP)(unsigned int);
  static GLCAP pglDisable = (GLCAP)GetProcAddress(GetModuleHandleA("opengl32.dll"), "glDisable");
  static GLCAP pglEnable = (GLCAP)GetProcAddress(GetModuleHandleA("opengl32.dll"), "glEnable");
  const BOOL bNoDepth = us_iDollDebug == 1 && pglDisable != NULL && pglEnable != NULL;
  if (bNoDepth) pglDisable(0x0B71);   // GL_DEPTH_TEST
  // (debugging, us_iDollDebug 4: depth test always passes, but written - the picture's own depth read back after)
  typedef void (WINAPI *GLDEPTHFUNC)(unsigned int);
  static GLDEPTHFUNC pglDepthFunc = (GLDEPTHFUNC)GetProcAddress(GetModuleHandleA("opengl32.dll"), "glDepthFunc");
  const BOOL bAlways = us_iDollDebug == 4 && pglDepthFunc != NULL;
  if (bAlways) pglDepthFunc(0x0207);  // GL_ALWAYS
  // (debugging: the GL depth state as the picture is drawn, once)
  typedef void (WINAPI *GLGETI)(unsigned int, int *);
  typedef void (WINAPI *GLGETF)(unsigned int, float *);
  typedef unsigned char (WINAPI *GLISEN)(unsigned int);
  static GLGETI pglGetIntegerv = (GLGETI)GetProcAddress(GetModuleHandleA("opengl32.dll"), "glGetIntegerv");
  static GLGETF pglGetFloatv = (GLGETF)GetProcAddress(GetModuleHandleA("opengl32.dll"), "glGetFloatv");
  static GLISEN pglIsEnabled = (GLISEN)GetProcAddress(GetModuleHandleA("opengl32.dll"), "glIsEnabled");
  static INDEX ctGlLogs = 0;
  if (ctGlLogs < 2 && pglGetIntegerv != NULL && pglGetFloatv != NULL && pglIsEnabled != NULL) {
    int iFunc = 0, iMask = 0;
    float afRange[2] = { 0, 0 };
    pglGetIntegerv(0x0B74, &iFunc);       // GL_DEPTH_FUNC
    pglGetIntegerv(0x0B72, &iMask);       // GL_DEPTH_WRITEMASK
    pglGetFloatv(0x0B70, afRange);        // GL_DEPTH_RANGE
    US_LOG(SB_TAG " doll GL %s: depth test %d, func 0x%X, write %d, range %g..%g\n", ctGlLogs == 0 ? "before" : "after setup",
      (INDEX)pglIsEnabled(0x0B71), iFunc, iMask, afRange[0], afRange[1]);
    typedef void (WINAPI *GLREAD)(int, int, int, int, unsigned int, unsigned int, void *);
    static GLREAD pglReadPixels = (GLREAD)GetProcAddress(GetModuleHandleA("opengl32.dll"), "glReadPixels");
    if (pglReadPixels != NULL) {
      float afDepth[3] = { -1, -1, -1 };
      const int w = pdp->GetWidth(), h = pdp->GetHeight();
      pglReadPixels(w / 2, h / 2, 1, 1, 0x1902, 0x1406, &afDepth[0]);       // the middle (the doll's way)
      pglReadPixels(w / 2, h / 10, 1, 1, 0x1902, 0x1406, &afDepth[1]);      // low: the floor near
      pglReadPixels(w / 2, h * 9 / 10, 1, 1, 0x1902, 0x1406, &afDepth[2]);  // high: the sky
      US_LOG(SB_TAG " doll GL depth: middle %g, floor %g, sky %g\n", afDepth[0], afDepth[1], afDepth[2]);
    }
    ctGlLogs++;
  }
  // (the spike's measure: the pixels around its middle read before and after it is drawn - no screenshot, so the
  // game's window needn't be in front)
  typedef void (WINAPI *GLREADPX)(int, int, int, int, unsigned int, unsigned int, void *);
  static GLREADPX pglReadPx = (GLREADPX)GetProcAddress(GetModuleHandleA("opengl32.dll"), "glReadPixels");
  FLOAT3D vScreen;
  aprDoll->ProjectCoordinate(_vPos, vScreen);
  const PIX pixI = pdp->dp_MinI + (PIX)vScreen(1);
  // (the projection's screen Y goes up from the drawport's bottom, measured 2026-10-19; GL's from the window's)
  const PIX pixJ = pdp->dp_Raster->ra_Height - 1 - (pdp->dp_MinJ + pdp->GetHeight() - (PIX)vScreen(2));
  const BOOL bOnScreen = vScreen(3) < 0.0f && vScreen(1) >= SEEN_SIDE && vScreen(1) < pdp->GetWidth() - SEEN_SIDE
    && vScreen(2) >= SEEN_SIDE && vScreen(2) < pdp->GetHeight() - SEEN_SIDE;
  UBYTE aubBefore[SEEN_SIDE * SEEN_SIDE * 4], aubAfter[SEEN_SIDE * SEEN_SIDE * 4];
  const BOOL bMeasure = bOnScreen && pglReadPx != NULL;
  if (bMeasure) pglReadPx(pixI - SEEN_SIDE / 2, pixJ - SEEN_SIDE / 2, SEEN_SIDE, SEEN_SIDE, 0x1908, 0x1401, aubBefore);
  float fWorldDepth = -1;
  if (bMeasure && bAlways) pglReadPx(pixI, pixJ, 1, 1, 0x1902, 0x1406, &fWorldDepth);
  _pmo->RenderModel(rm);
  if (bMeasure) {
    pglReadPx(pixI - SEEN_SIDE / 2, pixJ - SEEN_SIDE / 2, SEEN_SIDE, SEEN_SIDE, 0x1908, 0x1401, aubAfter);
    _ctSeen = 0;
    for (INDEX i = 0; i < SEEN_SIDE * SEEN_SIDE; i++) {
      INDEX iDiff = 0;
      for (INDEX c = 0; c < 3; c++) iDiff = Max(iDiff, (INDEX)Abs((INDEX)aubAfter[i * 4 + c] - (INDEX)aubBefore[i * 4 + c]));
      if (iDiff > 8) _ctSeen++;
    }
  } else {
    _ctSeen = -1;
  }
  if (ctGlLogs == 1 && pglGetIntegerv != NULL) {
    int iFunc = 0;
    float afRange[2] = { 0, 0 };
    pglGetIntegerv(0x0B74, &iFunc);
    pglGetFloatv(0x0B70, afRange);
    US_LOG(SB_TAG " doll GL after the model: func 0x%X, range %g..%g\n", iFunc, afRange[0], afRange[1]);
    ctGlLogs++;
  }
  EndModelRenderingView();
  if (bNoDepth) pglEnable(0x0B71);
  if (bAlways) {
    pglDepthFunc(0x0203);  // GL_LEQUAL, as the engine keeps it
    if (bMeasure) {
      float fDepth = -1;
      GlReadPixels()(pixI, pixJ, 1, 1, 0x1902, 0x1406, &fDepth);
      US_LOG(SB_TAG " depth probe: the picture at %.3f m (near %g, depth range %g..%g), depth %.6f; the world there %.6f\n",
        -vScreen(3), _fNearUsed, aprDoll->pr_fDepthBufferNear, aprDoll->pr_fDepthBufferFar, fDepth, fWorldDepth);
    }
    us_iDollDebug = 0;
  }
  _ctDrawn++;
};

void Reset(void) {
  // (the world took its entities with it - dropped, not let go: a let-go pointer into a freed entity takes a reference
  // off whatever the next world put there (Pickups.cpp, 2026-10-20))
  _penBody.ep_pen = NULL;
  _penLight.ep_pen = NULL;
  _bOn = FALSE;
};

CTString Status(void) {
  return CTString(0, "doll %s at %.2f %.2f %.2f, %.2f m/s; %u bounces; shot %u hits, %u misses; drawn %u times; "
    "seen %d of %d pixels (near %g); light %s, around it %.1f bright",
    _bOn ? "out" : "none", _vPos(1), _vPos(2), _vPos(3), _vVel.Length(), _ctBounces, _ctHits, _ctMisses, _ctDrawn,
    _ctSeen, SEEN_SIDE * SEEN_SIDE, _fNearUsed, _penLight != NULL ? "on" : "off", _fLit);
};

}; // namespace
