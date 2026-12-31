/* UltraSam - the rocket launcher's clock. See Clock.h. */
#include "StdH.h"
#include "Clock.h"
#include "VmDraw.h"
#include "Tga.h"
#include "SBridge.h"

#include <vector>

namespace rclock {

INDEX us_bRocketClock = TRUE;
FLOAT us_fClockSize = 0.12f;    // (Sam's launcher is drawn big: ULTRAKILL's 0.1 m was a speck on it)
FLOAT us_fClockTilt = 70.0f;    // (near facing the player, as ULTRAKILL's hologram)
// (on its body just behind its orange crossbar, where the brown part starts - picked by the owner, 2026-10-20; off its
// turning drum. Y: its middle over the body's top there)
FLOAT us_fClockX = 0.0f, us_fClockY = 0.035f, us_fClockZ = -0.24f;

static ULONG _ctDrawn = 0;

// its pictures (Mods\UltraSam\Hud\Clock_*.tga), made again in a new GL context
enum { P_RING, P_FILL, P_DOT, P_FADE, P_MARKER, P_ARM, P_COUNT };
static const char *const _astrPic[P_COUNT] = { "Clock_Ring", "Clock_Fill", "Clock_Dot", "Clock_Fade", "Clock_Marker",
  "Clock_Arm" };
struct Pic { BOOL bTried, bOk; INDEX w, h; std::vector<UBYTE> aub; unsigned int uGL; unsigned long ulGen; };
static Pic _apic[P_COUNT];

static unsigned int PicGL(INDEX i) {
  Pic &p = _apic[i];
  if (!p.bTried) {
    p.bTried = TRUE;
    p.bOk = tga::Read(_fnmApplicationPath + CTString("Mods\\UltraSam\\Hud\\") + _astrPic[i] + ".tga", p.w, p.h, p.aub);
    p.uGL = 0;
    p.ulGen = 0;
  }
  if (!p.bOk) return 0;
  if (p.uGL == 0 || p.ulGen != vmdraw::Generation()) {
    p.uGL = vmdraw::MakeTexture(p.w, p.h, &p.aub[0], false);
    p.ulGen = vmdraw::Generation();
  }
  return p.uGL;
};

// the canvas' plane: its middle and its axes (m, absolute), the view's space for drawing
struct Plane { FLOAT3D vC, vR, vU; FLOAT k; };

// (its canvas turned a quarter: its x up the plane, its y to the left - ULTRAKILL's HologramDisplay stands so on its body:
// its fade below it, a beam up from the gun; its arm at 12 when full, its fill round clockwise from there)
static FLOAT3D At(const Plane &pl, FLOAT x, FLOAT y) { return pl.vC + pl.vU * (x * pl.k) - pl.vR * (y * pl.k); };

// Its anchor on the gun's model: the body's top under the clock (its highest vertex within 3 cm there) and a vertex 15 cm
// ahead on it - its animated vertices each frame (Sam's idle lifts the gun in its own frames): the clock moved with the
// first, pitched with the line to the second. Found again for another model or another spot.
static CModelData *_pmdAnchor = NULL;
static FLOAT _fAnchorX = -999.0f, _fAnchorZ = -999.0f;
static INDEX _iAnchorA = -1, _iAnchorB = -1;
static FLOAT3D _vRestA(0, 0, 0), _vRestB(0, 0, 0);
static CStaticStackArray<FLOAT3D> _avVerts;

static void ModelVerts(CModelObject *pmo) {
  _avVerts.PopAll();
  FLOATmatrix3D mOne;
  mOne.Diagonal(1.0f);
  FLOAT3D vZero(0, 0, 0);
  pmo->GetModelVertices(_avVerts, mOne, vZero, 0.0f, 0.0f);
};

// (Sam's launcher's idle: his PlayerWeapons.es loops ROCKETLAUNCHER_ANIM_WAIT1 in hand)
#define ANIM_WAIT1 4

// (its rest: the idle's first frame, on a copy of the model - whatever the gun in hand plays now, its bring-up too)
static BOOL FindAnchor(CModelObject *pmo) {
  {
    CModelObject moRest;
    moRest.Copy(*pmo);
    if (moRest.GetAnimsCt() > ANIM_WAIT1) moRest.PlayAnim(ANIM_WAIT1, 0);
    ModelVerts(&moRest);
  }
  const INDEX ct = _avVerts.Count();
  INDEX iA = -1, iB = -1;
  FLOAT fTop = -1e9f, fNearB = 1e9f;
  for (INDEX i = 0; i < ct; i++) {
    const FLOAT3D &v = _avVerts[i];
    if (Abs(v(1) - us_fClockX) < 0.06f && Abs(v(3) - us_fClockZ) < 0.06f && v(2) > fTop) {
      fTop = v(2);
      iA = i;
    }
  }
  if (iA < 0) return FALSE;
  const FLOAT3D vWantB = _avVerts[iA] + FLOAT3D(0, 0, -0.15f);
  for (INDEX i = 0; i < ct; i++) {
    const FLOAT f = (_avVerts[i] - vWantB).Length();
    if (f < fNearB && i != iA) {
      fNearB = f;
      iB = i;
    }
  }
  _iAnchorA = iA;
  _iAnchorB = iB;
  _vRestA = _avVerts[iA];
  _vRestB = iB >= 0 ? _avVerts[iB] : _vRestA + FLOAT3D(0, 0, -0.15f);
  _pmdAnchor = pmo->GetData();
  _fAnchorX = us_fClockX;
  _fAnchorZ = us_fClockZ;
  US_LOG(SB_TAG " rocket clock: anchored on vertex %d (%.3f %.3f %.3f) of %d, pitched by %d\n", iA, _vRestA(1), _vRestA(2),
    _vRestA(3), ct, iB);
  return TRUE;
};

struct Batch {
  std::vector<float> afPos, afUV;
  std::vector<UBYTE> aub;
  std::vector<unsigned int> auIdx;
  void Vertex(CAnyProjection3D &apr, const FLOAT3D &v, FLOAT u, FLOAT t, const UBYTE *aubC) {
    FLOAT3D vV;
    apr->PreClip(v, vV);
    afPos.push_back(vV(1)); afPos.push_back(vV(2)); afPos.push_back(vV(3));
    afUV.push_back(u); afUV.push_back(t);
    for (INDEX k = 0; k < 4; k++) aub.push_back(aubC[k]);
  };
  void Draw(const float *afProj, const float *afRange, unsigned int uTex) {
    if (auIdx.empty() || uTex == 0) return;
    vmdraw::DrawWorld(afProj, afRange, uTex, &afPos[0], &afUV[0], &aub[0], (int)afPos.size() / 3, &auIdx[0], (int)auIdx.size(), 2);
  };
};

// One of its images: a rect (w x h canvas units) whose pivot (its share of it, Unity's: 0,0 bottom left) sits at (x, y),
// turned fDeg (Unity's z: anticlockwise) about it; its picture's rows from the top (v 0 there - Unity's v 1)
static void Rect(Batch &b, CAnyProjection3D &apr, const Plane &pl, FLOAT x, FLOAT y, FLOAT w, FLOAT h, FLOAT px, FLOAT py,
  FLOAT fDeg, const UBYTE *aubC) {
  const FLOAT s = Sin(fDeg), c = Cos(fDeg);
  const FLOAT ax[4] = { -px * w, (1 - px) * w, -px * w, (1 - px) * w };
  const FLOAT ay[4] = { -py * h, -py * h, (1 - py) * h, (1 - py) * h };
  const FLOAT au[4] = { 0, 1, 0, 1 }, av[4] = { 1, 1, 0, 0 };
  const unsigned int n = (unsigned int)(b.afPos.size() / 3);
  for (INDEX k = 0; k < 4; k++) {
    b.Vertex(apr, At(pl, x + ax[k] * c - ay[k] * s, y + ax[k] * s + ay[k] * c), au[k], av[k], aubC);
  }
  b.auIdx.push_back(n); b.auIdx.push_back(n + 1); b.auIdx.push_back(n + 2);
  b.auIdx.push_back(n + 2); b.auIdx.push_back(n + 1); b.auIdx.push_back(n + 3);
};

void Draw(CAnyProjection3D &aprWeapon, CDrawPort *pdp, const CPlacement3D &plWeapon, CModelObject *pmo, FLOAT fFill) {
  if (!us_bRocketClock || !vmdraw::Ready() || pdp == NULL || pmo == NULL || pmo->GetData() == NULL) return;
  fFill = Clamp(fFill, 0.0f, 1.0f);
  // its anchor on the body (found once a model and a spot), followed through the model's own animation
  if (_pmdAnchor != pmo->GetData() || _fAnchorX != us_fClockX || _fAnchorZ != us_fClockZ) {
    if (!FindAnchor(pmo)) return;
  }
  ModelVerts(pmo);
  if (_iAnchorA >= _avVerts.Count() || _iAnchorB >= _avVerts.Count() || _iAnchorB < 0) {
    _pmdAnchor = NULL;
    return;
  }
  const FLOAT3D vA = _avVerts[_iAnchorA], vB = _avVerts[_iAnchorB];
  // (its pitch now against its rest: the line to the second vertex, in the gun's up-ahead plane)
  const FLOAT fPitchRest = ATan2(_vRestB(2) - _vRestA(2), -(_vRestB(3) - _vRestA(3)));
  const FLOAT fPitchNow = ATan2(vB(2) - vA(2), -(vB(3) - vA(3)));
  const FLOAT d = fPitchNow - fPitchRest;
  // (its middle right over the spot asked - the anchor vertex near it gives the height and the following only - us_fClockY
  // over the body there, turned with it; tilted up towards the player, plus that turn)
  const FLOAT3D vOff(us_fClockX - _vRestA(1), us_fClockY, us_fClockZ - _vRestA(3));
  const FLOAT3D vOffNow(vOff(1), vOff(2) * Cos(d) - vOff(3) * Sin(d), vOff(2) * Sin(d) + vOff(3) * Cos(d));
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plWeapon.pl_OrientationAngle);
  const FLOAT a = us_fClockTilt + d;
  Plane pl;
  pl.vC = plWeapon.pl_PositionVector + (vA + vOffNow) * m;
  pl.vR = FLOAT3D(1, 0, 0) * m;
  pl.vU = FLOAT3D(0, Sin(a), -Cos(a)) * m;
  pl.k = us_fClockSize / 128.0f;
  // (its points into the view's space, and the projection they're drawn through: a copy of the gun's with no object
  // placement, its model view opened for it - as the rockets do)
  CAnyProjection3D apr = aprWeapon;
  apr->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  apr->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(apr, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  // its colours: the variant's blue (Freezeframe's: ColorBlindSettings' first) by each image's own alpha; the arm, its dot
  // white
  const UBYTE aubFaint[4] = { 64, 231, 255, 89 }, aubBlue[4] = { 64, 231, 255, 255 }, aubWhite[4] = { 255, 255, 255, 255 };
  vmdraw::Begin();
  {
    Batch b;   // Fade: 100 x 100 at (-30, 0), turned -90
    Rect(b, apr, pl, -30.0f, 0.0f, 100.0f, 100.0f, 0.5f, 0.5f, -90.0f, aubFaint);
    b.Draw(afProj, afRange, PicGL(P_FADE));
  }
  {
    Batch b;   // Outer Ring: the whole canvas
    Rect(b, apr, pl, 0.0f, 0.0f, 128.0f, 128.0f, 0.5f, 0.5f, 0.0f, aubFaint);
    b.Draw(afProj, afRange, PicGL(P_RING));
  }
  {
    Batch b;   // Quartermarkers: 3 x 50 from 44 out (in its 100 x 100), pointing in
    Rect(b, apr, pl, 0.0f, 44.0f, 3.0f, 50.0f, 0.5f, 0.0f, 180.0f, aubBlue);
    Rect(b, apr, pl, -44.0f, 0.0f, 3.0f, 50.0f, 0.5f, 0.0f, -90.0f, aubBlue);
    Rect(b, apr, pl, 0.0f, -44.0f, 3.0f, 50.0f, 0.5f, 0.0f, 0.0f, aubBlue);
    Rect(b, apr, pl, 44.0f, 0.0f, 3.0f, 50.0f, 0.5f, 0.0f, 90.0f, aubBlue);
    b.Draw(afProj, afRange, PicGL(P_MARKER));
  }
  if (fFill > 0.0f) {
    // Inner Ring: 96 across, filled round from the right, clockwise, its share the freeze left (Radial360, origin Right)
    Batch b;
    const INDEX ctSeg = Max((INDEX)ceilf(48.0f * fFill), (INDEX)1);
    const unsigned int n0 = (unsigned int)(b.afPos.size() / 3);
    b.Vertex(apr, At(pl, 0.0f, 0.0f), 0.5f, 0.5f, aubFaint);
    for (INDEX i = 0; i <= ctSeg; i++) {
      const FLOAT fDeg = -360.0f * fFill * i / ctSeg;
      const FLOAT cx = Cos(fDeg), sy = Sin(fDeg);
      b.Vertex(apr, At(pl, 48.0f * cx, 48.0f * sy), 0.5f + 0.5f * cx, 0.5f - 0.5f * sy, aubFaint);
    }
    for (INDEX i = 0; i < ctSeg; i++) {
      b.auIdx.push_back(n0); b.auIdx.push_back(n0 + 1 + i); b.auIdx.push_back(n0 + 2 + i);
    }
    b.Draw(afProj, afRange, PicGL(P_FILL));
  }
  {
    // Clock Center (15 across) turned to lerp(360, 0, fill); its Arm 5 x 50 at 30 out along it, turned -90 more
    const FLOAT fArm = 360.0f * (1.0f - fFill);
    Batch b;
    Rect(b, apr, pl, 0.0f, 0.0f, 15.0f, 15.0f, 0.5f, 0.5f, fArm, aubWhite);
    b.Draw(afProj, afRange, PicGL(P_DOT));
    Batch b2;
    Rect(b2, apr, pl, 30.0f * Cos(fArm), 30.0f * Sin(fArm), 5.0f, 50.0f, 0.5f, 0.5f, fArm - 90.0f, aubWhite);
    b2.Draw(afProj, afRange, PicGL(P_ARM));
  }
  vmdraw::End();
  _ctDrawn++;
};

ULONG Drawn(void) { return _ctDrawn; };

void Reset(void) { _pmdAnchor = NULL; };

}; // namespace
