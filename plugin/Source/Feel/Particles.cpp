/* UltraSam - ULTRAKILL's effects as its particle systems. See Particles.h. */
#include "StdH.h"
#include "Particles.h"
#include "Perf.h"
#include "VmDraw.h"
#include "Tga.h"
#include "SBridge.h"
#include "Lights.h"
#include "Sweep.h"
#include "GameTime.h"
#include "Helper.h"
#include "Chunks.h"
#include "RealTime.h"
#include <float.h>
#include <xmmintrin.h>
#include <vector>
#include <string>
#include <map>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

namespace particles {

INDEX us_bParticles = TRUE;

static const FLOAT U = 1.9f / 2.9f;      // m in a unit (D-013)
static const FLOAT GRAVITY = 40.0f;      // u/s2: its Physics.gravity
static const INDEX MAX_TRAIL = 24;       // points a trail keeps
INDEX us_iTrailPoints = 12;              // ...at most, the last ones (the cost: hundreds of drops' trails)
FLOAT us_fTrailFar = 15.0f;             // m: past it a trail's points drawn every 2nd, past twice it every 3rd (0: all)
FLOAT us_fBlindDropLife = 1.0f;          // a drop that doesn't look for the world lives no longer (s)

// ---- its curves and gradients (Unity's MinMaxCurve, MinMaxGradient)
struct Curve {
  INDEX iState;   // 0 a constant, 1 a curve, 2 between two curves, 3 between two constants
  FLOAT fScalar, fMin;
  std::vector<FLOAT> aMax, aMin;   // t, v pairs
  Curve() : iState(0), fScalar(0), fMin(0) {};
};

static FLOAT Points(const std::vector<FLOAT> &a, FLOAT t) {
  const INDEX ct = (INDEX)a.size() / 2;
  if (ct == 0) return 1.0f;
  if (t <= a[0]) return a[1];
  for (INDEX i = 1; i < ct; i++) {
    if (t <= a[i * 2]) {
      const FLOAT t0 = a[i * 2 - 2], t1 = a[i * 2];
      const FLOAT f = t1 > t0 ? (t - t0) / (t1 - t0) : 1.0f;
      return a[i * 2 - 1] + (a[i * 2 + 1] - a[i * 2 - 1]) * f;
    }
  }
  return a[ct * 2 - 1];
};

static FLOAT Eval(const Curve &c, FLOAT t, FLOAT r) {
  switch (c.iState) {
    case 1: return Points(c.aMax, t) * c.fScalar;
    case 2: return (Points(c.aMin, t) + (Points(c.aMax, t) - Points(c.aMin, t)) * r) * c.fScalar;
    case 3: return c.fMin + (c.fScalar - c.fMin) * r;
    default: return c.fScalar;
  }
};

struct Gradient {
  std::vector<FLOAT> aC, aA;   // t r g b ; t a
};

static void EvalGradient(const Gradient &g, FLOAT t, FLOAT *af) {
  // (its colour keys, its alpha keys - blended)
  const INDEX ctC = (INDEX)g.aC.size() / 4, ctA = (INDEX)g.aA.size() / 2;
  af[0] = af[1] = af[2] = af[3] = 1.0f;
  if (ctC > 0) {
    INDEX i = 0;
    while (i < ctC - 1 && t > g.aC[(i + 1) * 4]) i++;
    if (i >= ctC - 1 || t <= g.aC[0]) {
      const INDEX k = t <= g.aC[0] ? 0 : ctC - 1;
      for (INDEX c = 0; c < 3; c++) af[c] = g.aC[k * 4 + 1 + c];
    } else {
      const FLOAT t0 = g.aC[i * 4], t1 = g.aC[(i + 1) * 4], f = t1 > t0 ? (t - t0) / (t1 - t0) : 1.0f;
      for (INDEX c = 0; c < 3; c++) af[c] = g.aC[i * 4 + 1 + c] + (g.aC[(i + 1) * 4 + 1 + c] - g.aC[i * 4 + 1 + c]) * f;
    }
  }
  if (ctA > 0) {
    INDEX i = 0;
    while (i < ctA - 1 && t > g.aA[(i + 1) * 2]) i++;
    if (i >= ctA - 1 || t <= g.aA[0]) {
      af[3] = g.aA[(t <= g.aA[0] ? 0 : ctA - 1) * 2 + 1];
    } else {
      const FLOAT t0 = g.aA[i * 2], t1 = g.aA[(i + 1) * 2], f = t1 > t0 ? (t - t0) / (t1 - t0) : 1.0f;
      af[3] = g.aA[i * 2 + 1] + (g.aA[(i + 1) * 2 + 1] - g.aA[i * 2 + 1]) * f;
    }
  }
};

struct Colour {
  INDEX iState;   // 0 a colour, 1 a gradient, 2 between two colours, 3 between two gradients, 4 a random one of the gradient
  FLOAT afMax[4], afMin[4];
  Gradient gMax, gMin;
  Colour() : iState(0) { for (INDEX i = 0; i < 4; i++) afMax[i] = afMin[i] = 1.0f; };
};

static void Eval(const Colour &c, FLOAT t, FLOAT r, FLOAT *af) {
  FLOAT a0[4], a1[4];
  switch (c.iState) {
    case 1: EvalGradient(c.gMax, t, af); return;
    case 2: for (INDEX i = 0; i < 4; i++) af[i] = c.afMin[i] + (c.afMax[i] - c.afMin[i]) * r; return;
    case 3:
      EvalGradient(c.gMin, t, a0);
      EvalGradient(c.gMax, t, a1);
      for (INDEX i = 0; i < 4; i++) af[i] = a0[i] + (a1[i] - a0[i]) * r;
      return;
    case 4: EvalGradient(c.gMax, r, af); return;
    default: for (INDEX i = 0; i < 4; i++) af[i] = c.afMax[i]; return;
  }
};

// ---- its effects' settings
enum Blend { B_INVISIBLE = 0, B_ADD, B_ALPHA, B_PREMUL, B_MUL2, B_TEST };
struct Material {
  INDEX iBlend;
  FLOAT afColour[4];
  FLOAT afColourWas[4];   // the material's own where its shader takes its tint instead (bWas): drawn so, us_bUkTrails 0
  BOOL bWas;
  BOOL bCut;              // the blood drops' trails': read as premultiplied by the modes another shader left in their
                          // material - theirs (psx/unlit/alphatest/nocull) cuts by its alpha, opaque (ApplyLooks)
  FLOAT fCutoff;
  std::string strTexture;
  Material() : iBlend(B_INVISIBLE), bWas(FALSE), bCut(FALSE), fCutoff(0.5f) {
    for (INDEX i = 0; i < 4; i++) afColour[i] = afColourWas[i] = 1.0f;
  };
};

struct Burst { FLOAT fTime, fCount, fInterval, fProbability; INDEX ctCycles; };

struct System {
  std::string strName;
  FLOAT afPos[3], afRot[4], afScale[3];   // under the effect's root (its axes: x right, y up, z ahead)
  FLOAT fDuration;
  BOOL bLoop, bWorld;
  INDEX ctMax;
  Curve cLifetime, cSpeed, cSize, cGravity, cDelay, cRate, cSizeLife, cTrailLifetime, cTrailWidth;
  Curve cRotation;    // its particles' turn at birth (radians; none of its effects turns them after)
  Colour colStart, colLife, colTrailLife, colTrail;
  BOOL bColourLife, bSizeLife;
  INDEX iShape;
  FLOAT fRadius, fAngle, fArc, fRadiusThickness, fLength;
  FLOAT afShapePos[3], afShapeRot[4], afShapeScale[3];
  FLOAT fRandomDir, fSphericalDir;
  std::vector<Burst> abursts;
  BOOL bTrail;
  FLOAT fTrailRatio, fTrailMinDist;
  BOOL bTrailDie, bTrailSizeWidth, bTrailInherit;
  BOOL bTrailWorld;   // its trails' points in the world (0: in its own space - they go along with it, as a slide's sparks')
  INDEX iRenderMode;
  Material amat[2];
  BOOL bCollide;
  BOOL bTinted;       // its particles the colour of the surface they're off (TintBy)
  System() : fDuration(1), bLoop(FALSE), bWorld(FALSE), ctMax(1000), bColourLife(FALSE), bSizeLife(FALSE), iShape(0),
    fRadius(1), fAngle(25), fArc(360), fRadiusThickness(1), fLength(5), fRandomDir(0), fSphericalDir(0), bTrail(FALSE),
    fTrailRatio(1), fTrailMinDist(0.2f), bTrailDie(TRUE), bTrailSizeWidth(TRUE), bTrailInherit(FALSE), bTrailWorld(FALSE), iRenderMode(0),
    bCollide(FALSE), bTinted(FALSE) {
    afPos[0] = afPos[1] = afPos[2] = 0; afRot[0] = afRot[1] = afRot[2] = 0; afRot[3] = 1;
    afScale[0] = afScale[1] = afScale[2] = 1;
    afShapePos[0] = afShapePos[1] = afShapePos[2] = 0; afShapeRot[0] = afShapeRot[1] = afShapeRot[2] = 0; afShapeRot[3] = 1;
    afShapeScale[0] = afShapeScale[1] = afShapeScale[2] = 1;
  };
};

// its sprites and meshes (a SpriteRenderer, a MeshRenderer: drawn as they are) and their ScaleNFade
struct Xform { FLOAT afPos[3], afRot[4], afScale[3]; };
struct Flat {
  BOOL bMesh;
  Material mat;
  FLOAT fW, fH;                       // a sprite's quad (u, in its xy plane)
  FLOAT fEmission;                    // a lit mesh's own light
  BOOL bLit;
  BOOL bFade;                         // its alpha (a sprite's colour's, a mesh's _OpacScale) down by fFadeSpeed a second
  FLOAT fFadeSpeed, fScaleSpeed;      // (gone at 0); its scale up by fScaleSpeed a second
  FLOAT fFadeDelay;                   // its fade from so long on (an Explosion's: once past its size)
  FLOAT fCamNear, fCamFar;            // its material's camera fade (u ahead of the eye): none at near, whole from far
  std::vector<Xform> axf;             // its own transform first, up to the root's child
  std::vector<FLOAT> afVert;          // a mesh's: x y z u v each
  std::vector<unsigned int> auTri;
  FLOAT fTexMean;                     // its texture's texels on the whole (TexMean: read with the effect - not on the
                                      // helper thread, a build there reads no file)
};

struct Effect {
  BOOL bTried, bOk;
  FLOAT afRootPos[3], afRootRot[4];   // the root's own place (spawned on something)
  FLOAT afRootScale[3];               // the root's scale (its sprites and meshes under it)
  FLOAT fGrowSpeed, fGrowMax;         // its PhysicalShockwave: the root's x and z grow, then its faders fade
  std::vector<System> asys;
  std::vector<Flat> aflat;
  std::map<std::string, Gradient> mapGradients;
  // its Point Lights: where (its axes, u), colour, range, intensity, fade (lights::Fade) and its speed, life
  struct LightDef { FLOAT afPos[3], afColour[3], fRange, fIntensity, fFade, fLife; INDEX iFade; };
  std::vector<LightDef> alights;
};
static std::map<std::string, Effect> _mapEffects;
static FLOAT Rnd(void);
static FLOAT TexMean(const std::string &str);

// its blood stains (BloodStain.txt)
struct StainDef { BOOL bTried, bOk; FLOAT fSize, afColour[4], fChance; INDEX ctTiles; std::string strTexture; };
static StainDef _sd = { FALSE, FALSE, 0.32f, { 0.82f, 0, 0, 1 }, 0.5f, 5, "" };
struct Stain { FLOAT3D vAt, vA, vB; INDEX iTile; };
static std::vector<Stain> _astains;
static const INDEX MAX_STAINS = 4096;
static ULONG _ctStains = 0;

static void ReadStain(void) {
  if (_sd.bTried) return;
  _sd.bTried = TRUE;
  FILE *f = fopen((_fnmApplicationPath + "Mods\\UltraSam\\Particles\\BloodStain.txt").str_String, "r");
  if (f == NULL) return;
  char achLine[512], achTex[128];
  while (fgets(achLine, sizeof(achLine), f) != NULL) {
    float s, r, g, b, a, c;
    int ct;
    if (sscanf(achLine, "stain %f %f %f %f %f %d %f %127s", &s, &r, &g, &b, &a, &ct, &c, achTex) == 8) {
      _sd.fSize = s; _sd.afColour[0] = r; _sd.afColour[1] = g; _sd.afColour[2] = b; _sd.afColour[3] = a;
      _sd.ctTiles = Max((INDEX)ct, (INDEX)1); _sd.fChance = c; _sd.strTexture = achTex;
      _sd.bOk = TRUE;
    }
  }
  fclose(f);
};

// a stain where a drop hit a polygon of the world (its normal), turned anyhow
// the stains over ULTRAKILL's (the owner: "the drops are too small - bigger, and stretched over what they fall on"): size,
// and how far a drop that hits slantwise is drawn out along its way (a straight one stays round)
FLOAT us_fStainSize = 6.0f;
FLOAT us_fStainStretch = 1.6f;

static void AddStain(const FLOAT3D &vHit, const FLOAT3D &vNormal, const FLOAT3D &vWay) {
  ReadStain();
  // (its chance rolled as the drop was born: only those that leave one look for the world)
  if (!_sd.bOk) return;
  // (its way along the surface: the stain's long side; a drop straight on - a turn at random)
  FLOAT3D vWayN = vWay;
  vWayN.SafeNormalize();
  FLOAT3D vAlong = vWayN - vNormal * (vWayN % vNormal);
  const FLOAT fSlant = vAlong.Length();   // 0: straight on, 1: grazing
  FLOAT3D vA, vB0;
  if (fSlant > 0.05f) {
    vA = vAlong / fSlant;
    vB0 = vNormal * vA;
  } else {
    vA = Abs(vNormal(2)) < 0.9f ? FLOAT3D(0, 1, 0) * vNormal : FLOAT3D(1, 0, 0) * vNormal;
    vA.SafeNormalize();
    const FLOAT3D vB1 = vNormal * vA;
    const FLOAT fTurn = Rnd() * 6.2831853f;
    const FLOAT3D vT = vA * cosf(fTurn) + vB1 * sinf(fTurn);
    vB0 = vB1 * cosf(fTurn) - vA * sinf(fTurn);
    vA = vT;
  }
  const FLOAT fHalf = _sd.fSize * U * 0.5f * us_fStainSize * (0.8f + 0.45f * Rnd());
  const FLOAT fLong = 1.0f + us_fStainStretch * fSlant;
  Stain st;
  st.vAt = vHit + vNormal * 0.005f;
  st.vA = vA * (fHalf * fLong);
  st.vB = vB0 * fHalf;
  st.iTile = (INDEX)(Rnd() * _sd.ctTiles) % _sd.ctTiles;
  // (full: the oldest one's place taken, round - not all 4096 moved down a place for each new one)
  static INDEX _iOldest = 0;
  if ((INDEX)_astains.size() >= MAX_STAINS) {
    _iOldest %= (INDEX)_astains.size();
    _astains[_iOldest++] = st;
  } else {
    _astains.push_back(st);
  }
  _ctStains++;
};

void TestStains(CEntity *pen, INDEX ct, FLOAT fRadius) {
  Join();
  if (pen == NULL) return;
  ReadStain();
  const FLOAT3D vDown = ((CMovableEntity *)pen)->en_vGravityDir;
  const FLOAT3D vAt = pen->GetPlacement().pl_PositionVector - vDown * 2.0f;
  const FLOAT3D vA = Abs(vDown(2)) < 0.9f ? FLOAT3D(0, 1, 0) * vDown : FLOAT3D(1, 0, 0) * vDown;
  const FLOAT3D vB = vDown * vA;
  INDEX ctMade = 0;
  for (INDEX i = 0; i < ct * 4 && ctMade < ct; i++) {
    const FLOAT fR = fRadius * sqrtf(Rnd()), fTurn = Rnd() * 6.2831853f;
    const FLOAT3D vFrom = vAt + (vA * cosf(fTurn) + vB * sinf(fTurn)) * fR;
    CCastRay cr(sweep::CastFrom(vFrom), vFrom, vFrom + vDown * 60.0f);
    cr.cr_ttHitModels = CCastRay::TT_NONE;
    cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
    cr.cr_bPhysical = TRUE;
    pen->GetWorld()->CastRay(cr);
    if (cr.cr_penHit == NULL || cr.cr_pbpoBrushPolygon == NULL) continue;
    FLOAT3D vN = (FLOAT3D &)cr.cr_pbpoBrushPolygon->bpo_pbplPlane->bpl_plAbsolute;
    vN.SafeNormalize();
    if ((vN % vDown) > 0.0f) vN = -vN;
    AddStain(cr.cr_vHit, vN, vDown);
    ctMade++;
  }
  US_LOG(SB_TAG " test stains: %d laid within %.0f m (%d kept)\n", ctMade, fRadius, (INDEX)_astains.size());
};

// ---- small maths in its own axes (Unity's: left-handed, x right, y up, z ahead)
static void QRotate(const FLOAT *q, const FLOAT *v, FLOAT *o) {
  // v + 2w(q x v) + 2 q x (q x v)
  const FLOAT tx = 2.0f * (q[1] * v[2] - q[2] * v[1]), ty = 2.0f * (q[2] * v[0] - q[0] * v[2]), tz = 2.0f * (q[0] * v[1] - q[1] * v[0]);
  o[0] = v[0] + q[3] * tx + (q[1] * tz - q[2] * ty);
  o[1] = v[1] + q[3] * ty + (q[2] * tx - q[0] * tz);
  o[2] = v[2] + q[3] * tz + (q[0] * ty - q[1] * tx);
};

// Unity's Quaternion.Euler (degrees): about z, then x, then y
static void Euler(FLOAT x, FLOAT y, FLOAT z, FLOAT *q) {
  const FLOAT d = 3.14159265f / 360.0f;
  const FLOAT cx = cosf(x * d), sx = sinf(x * d), cy = cosf(y * d), sy = sinf(y * d), cz = cosf(z * d), sz = sinf(z * d);
  q[0] = cy * sx * cz + sy * cx * sz;
  q[1] = sy * cx * cz - cy * sx * sz;
  q[2] = cy * cx * sz - sy * sx * cz;
  q[3] = cy * cx * cz + sy * sx * sz;
};

static FLOAT Rnd(void) { return (FLOAT)rand() / (FLOAT)RAND_MAX; };

// ---- reading an effect's file
static std::vector<FLOAT> Numbers(const char *str, const char **ppRest = NULL) {
  std::vector<FLOAT> a;
  const char *p = str;
  while (*p != 0) {
    while (*p == ' ') p++;
    if (*p == 0) break;
    char *pEnd = NULL;
    const double d = strtod(p, &pEnd);
    if (pEnd == p) break;
    a.push_back((FLOAT)d);
    p = pEnd;
  }
  if (ppRest != NULL) *ppRest = p;
  return a;
};

static void ReadPoints(const std::vector<FLOAT> &a, size_t &i, std::vector<FLOAT> &aOut) {
  if (i >= a.size()) return;
  const INDEX ct = (INDEX)a[i++];
  for (INDEX k = 0; k < ct * 2 && i < a.size(); k++) aOut.push_back(a[i++]);
};

static void ReadGradient(const std::vector<FLOAT> &a, size_t &i, Gradient &g) {
  if (i >= a.size()) return;
  const INDEX ctC = (INDEX)a[i++];
  for (INDEX k = 0; k < ctC * 4 && i < a.size(); k++) g.aC.push_back(a[i++]);
  if (i >= a.size()) return;
  const INDEX ctA = (INDEX)a[i++];
  for (INDEX k = 0; k < ctA * 2 && i < a.size(); k++) g.aA.push_back(a[i++]);
};

static Curve *CurveOf(System &s, const std::string &str) {
  if (str == "lifetime") return &s.cLifetime;
  if (str == "speed") return &s.cSpeed;
  if (str == "size") return &s.cSize;
  if (str == "gravity") return &s.cGravity;
  if (str == "rotation") return &s.cRotation;
  if (str == "delay") return &s.cDelay;
  if (str == "rate") return &s.cRate;
  if (str == "size_life") { s.bSizeLife = TRUE; return &s.cSizeLife; }
  if (str == "trail_lifetime") return &s.cTrailLifetime;
  if (str == "trail_width") return &s.cTrailWidth;
  return NULL;
};

static Colour *ColourOf(System &s, const std::string &str) {
  if (str == "color") return &s.colStart;
  if (str == "color_life") { s.bColourLife = TRUE; return &s.colLife; }
  if (str == "trail_color_life") return &s.colTrailLife;
  if (str == "trail_color") return &s.colTrail;
  return NULL;
};

static Effect &Load(const char *strEffect) {
  Effect &e = _mapEffects[strEffect];
  if (e.bTried) return e;
  e.bTried = TRUE;
  e.bOk = FALSE;
  e.afRootPos[0] = e.afRootPos[1] = e.afRootPos[2] = 0.0f;
  e.afRootRot[0] = e.afRootRot[1] = e.afRootRot[2] = 0.0f;
  e.afRootRot[3] = 1.0f;
  e.afRootScale[0] = e.afRootScale[1] = e.afRootScale[2] = 1.0f;
  e.fGrowSpeed = e.fGrowMax = 0.0f;
  e.aflat.clear();
  e.alights.clear();
  FILE *f = fopen((_fnmApplicationPath + CTString("Mods\\UltraSam\\Particles\\") + strEffect + ".txt").str_String, "r");
  if (f == NULL) return e;
  char achLine[4096];
  System *ps = NULL;
  while (fgets(achLine, sizeof(achLine), f) != NULL) {
    char achKey[32] = "", achWhat[64] = "";
    if (sscanf(achLine, "%31s", achKey) != 1) continue;
    const std::string strKey = achKey;
    const char *pRest = achLine + strlen(achKey);
    if (strKey == "system") {
      e.asys.push_back(System());
      ps = &e.asys.back();
      sscanf(pRest, "%63s", achWhat);
      ps->strName = achWhat;
      continue;
    }
    if (strKey == "root") {
      const std::vector<FLOAT> a = Numbers(pRest);
      if (a.size() >= 7) {
        for (INDEX k = 0; k < 3; k++) e.afRootPos[k] = a[k];
        for (INDEX k = 0; k < 4; k++) e.afRootRot[k] = a[3 + k];
      }
      continue;
    }
    if (strKey == "light") {
      // light px py pz r g b <range> <intensity> <fade kind> <fade speed> <life>
      const std::vector<FLOAT> a = Numbers(pRest);
      if (a.size() >= 11) {
        Effect::LightDef ld;
        for (INDEX k = 0; k < 3; k++) { ld.afPos[k] = a[k]; ld.afColour[k] = a[3 + k]; }
        ld.fRange = a[6]; ld.fIntensity = a[7]; ld.iFade = (INDEX)a[8]; ld.fFade = a[9]; ld.fLife = a[10] > 0.0f ? a[10] : 1.0f;
        e.alights.push_back(ld);
      }
      continue;
    }
    if (strKey == "rootscale" || strKey == "grow") {
      const std::vector<FLOAT> a = Numbers(pRest);
      if (strKey == "rootscale" && a.size() >= 3) for (INDEX k = 0; k < 3; k++) e.afRootScale[k] = a[k];
      if (strKey == "grow" && a.size() >= 2) { e.fGrowSpeed = a[0]; e.fGrowMax = a[1]; }
      continue;
    }
    if (strKey == "sprite" || strKey == "mesh") {
      // sprite <blend> r g b a <texture> <w> <h> <fade> <fadeSpeed> <scaleSpeed> <n> xforms;
      // mesh <blend> r g b a <texture> <emission> <lit> <fade> <fadeSpeed> <nv> <nt> <n> xforms
      char achBlend[16] = "", achTex[64] = "";
      float r, g, b, al;
      int ctRead = 0;
      if (sscanf(pRest, "%15s %f %f %f %f %63s%n", achBlend, &r, &g, &b, &al, achTex, &ctRead) != 6) continue;
      const std::vector<FLOAT> a = Numbers(pRest + ctRead);
      Flat fl;
      fl.bMesh = strKey == "mesh";
      const std::string strB = achBlend;
      fl.mat.iBlend = strB == "add" ? B_ADD : strB == "premul" ? B_PREMUL : strB == "mul2" ? B_MUL2 : strB == "test" ? B_TEST :
        strB == "invisible" ? B_INVISIBLE : B_ALPHA;
      fl.mat.afColour[0] = r; fl.mat.afColour[1] = g; fl.mat.afColour[2] = b; fl.mat.afColour[3] = al;
      fl.mat.strTexture = strcmp(achTex, "-") == 0 ? "" : achTex;
      fl.fW = fl.fH = 1.0f; fl.fEmission = 0.0f; fl.bLit = FALSE; fl.fScaleSpeed = 0.0f; fl.fFadeDelay = 0.0f;
      fl.fCamNear = fl.fCamFar = 0.0f;
      size_t i = 0, ctV = 0, ctT = 0;
      if (!fl.bMesh) {
        if (a.size() < 6) continue;
        fl.fW = a[0]; fl.fH = a[1]; fl.bFade = a[2] != 0; fl.fFadeSpeed = a[3]; fl.fScaleSpeed = a[4];
        i = 5;
      } else {
        if (a.size() < 7) continue;
        fl.fEmission = a[0]; fl.bLit = a[1] != 0; fl.bFade = a[2] != 0; fl.fFadeSpeed = a[3];
        ctV = (size_t)a[4]; ctT = (size_t)a[5];
        i = 6;
      }
      const size_t ctX = (size_t)a[i++];
      for (size_t x = 0; x < ctX && i + 10 <= a.size(); x++, i += 10) {
        Xform xf;
        for (INDEX k = 0; k < 3; k++) xf.afPos[k] = a[i + k];
        for (INDEX k = 0; k < 4; k++) xf.afRot[k] = a[i + 3 + k];
        for (INDEX k = 0; k < 3; k++) xf.afScale[k] = a[i + 7 + k];
        fl.axf.push_back(xf);
      }
      fl.afVert.reserve(ctV * 5);
      fl.auTri.reserve(ctT * 3);
      e.aflat.push_back(fl);
      continue;
    }
    if (strKey == "flatgrow" && !e.aflat.empty()) {
      // flatgrow <scaleSpeed> <fadeDelay> <fadeSpeed> - the last one's, an Explosion's growth and fade
      const std::vector<FLOAT> a = Numbers(pRest);
      if (a.size() >= 3) {
        Flat &fl = e.aflat.back();
        fl.fScaleSpeed = a[0]; fl.fFadeDelay = a[1]; fl.fFadeSpeed = a[2]; fl.bFade = TRUE;
      }
      continue;
    }
    if (strKey == "camfade" && !e.aflat.empty()) {
      // camfade <near> <far> - the last one's material's camera fade (u ahead of the eye)
      const std::vector<FLOAT> a = Numbers(pRest);
      if (a.size() >= 2 && a[1] > a[0]) {
        Flat &fl = e.aflat.back();
        fl.fCamNear = a[0]; fl.fCamFar = a[1];
      }
      continue;
    }
    if ((strKey == "mv" || strKey == "mt") && !e.aflat.empty()) {
      const std::vector<FLOAT> a = Numbers(pRest);
      Flat &fl = e.aflat.back();
      if (strKey == "mv" && a.size() >= 5) for (INDEX k = 0; k < 5; k++) fl.afVert.push_back(a[k]);
      if (strKey == "mt" && a.size() >= 3) for (INDEX k = 0; k < 3; k++) fl.auTri.push_back((unsigned int)a[k]);
      continue;
    }
    if (strKey == "gradient") {
      sscanf(pRest, "%63s", achWhat);
      const std::vector<FLOAT> a = Numbers(pRest + strlen(achWhat) + 1);
      size_t i = 0;
      ReadGradient(a, i, e.mapGradients[achWhat]);
      continue;
    }
    if (ps == NULL) continue;
    System &s = *ps;
    if (strKey == "curve" || strKey == "grad" || strKey == "material") {
      sscanf(pRest, "%63s", achWhat);
      pRest = strstr(pRest, achWhat) + strlen(achWhat);
    }
    if (strKey == "material") {
      // material <slot> <blend> r g b a <cutoff> <texture> [r g b a - the material's own, its shader taking its tint]
      const INDEX iSlot = atoi(achWhat);
      char achBlend[16] = "", achTex[64] = "";
      float r, g, b, al, cut, r0, g0, b0, al0;
      const int ct = sscanf(pRest, "%15s %f %f %f %f %f %63s %f %f %f %f", achBlend, &r, &g, &b, &al, &cut, achTex, &r0, &g0,
        &b0, &al0);
      if (ct >= 7 && iSlot >= 0 && iSlot < 2) {
        Material &m = s.amat[iSlot];
        const std::string strB = achBlend;
        m.iBlend = strB == "add" ? B_ADD : strB == "alpha" ? B_ALPHA : strB == "premul" ? B_PREMUL : strB == "mul2" ? B_MUL2 :
          strB == "test" ? B_TEST : B_INVISIBLE;
        m.afColour[0] = r; m.afColour[1] = g; m.afColour[2] = b; m.afColour[3] = al;
        m.bWas = ct == 11;
        if (m.bWas) { m.afColourWas[0] = r0; m.afColourWas[1] = g0; m.afColourWas[2] = b0; m.afColourWas[3] = al0; }
        m.fCutoff = cut;
        m.strTexture = strcmp(achTex, "-") == 0 ? "" : achTex;
        m.bCut = m.iBlend == B_PREMUL && m.strTexture == "blooddroptrail";
        if (m.bCut && us_iUkLooks) m.iBlend = B_TEST;
      }
      continue;
    }
    if (strKey == "collide") {
      s.bCollide = TRUE;
      continue;
    }
    if (strKey == "tinted") {
      s.bTinted = TRUE;
      continue;
    }
    const std::vector<FLOAT> a = Numbers(pRest);
    size_t i = 0;
    if (strKey == "xform" && a.size() >= 10) {
      for (INDEX k = 0; k < 3; k++) s.afPos[k] = a[k];
      for (INDEX k = 0; k < 4; k++) s.afRot[k] = a[3 + k];
      for (INDEX k = 0; k < 3; k++) s.afScale[k] = a[7 + k];
    } else if (strKey == "main" && a.size() >= 4) {
      s.fDuration = a[0]; s.bLoop = a[1] != 0; s.bWorld = a[2] != 0; s.ctMax = (INDEX)a[3];
    } else if (strKey == "curve" && a.size() >= 3) {
      Curve *pc = CurveOf(s, achWhat);
      if (pc != NULL) {
        pc->iState = (INDEX)a[0]; pc->fScalar = a[1]; pc->fMin = a[2];
        i = 3;
        ReadPoints(a, i, pc->aMax);
        ReadPoints(a, i, pc->aMin);
      }
    } else if (strKey == "grad" && a.size() >= 9) {
      Colour *pc = ColourOf(s, achWhat);
      if (pc != NULL) {
        pc->iState = (INDEX)a[0];
        for (INDEX k = 0; k < 4; k++) { pc->afMax[k] = a[1 + k]; pc->afMin[k] = a[5 + k]; }
        i = 9;
        ReadGradient(a, i, pc->gMax);
        ReadGradient(a, i, pc->gMin);
      }
    } else if (strKey == "shape" && a.size() >= 17) {
      s.iShape = (INDEX)a[0]; s.fRadius = a[1]; s.fAngle = a[2]; s.fArc = a[3]; s.fRadiusThickness = a[4]; s.fLength = a[5];
      for (INDEX k = 0; k < 3; k++) s.afShapePos[k] = a[6 + k];
      Euler(a[9], a[10], a[11], s.afShapeRot);
      for (INDEX k = 0; k < 3; k++) s.afShapeScale[k] = a[12 + k];
      s.fRandomDir = a[15]; s.fSphericalDir = a[16];
    } else if (strKey == "burst" && a.size() >= 5) {
      Burst b = { a[0], a[1], a[3], a[4], (INDEX)a[2] };
      s.abursts.push_back(b);
    } else if (strKey == "trail" && a.size() >= 6) {
      s.bTrail = TRUE; s.fTrailRatio = a[0]; s.fTrailMinDist = a[1]; s.bTrailDie = a[3] != 0; s.bTrailSizeWidth = a[4] != 0;
      s.bTrailInherit = a[5] != 0; s.bTrailWorld = a[2] != 0;
    } else if (strKey == "render" && a.size() >= 1) {
      s.iRenderMode = (INDEX)a[0];
    }
  }
  fclose(f);
  // (a mesh's triangles only where its vertices are)
  for (size_t i = 0; i < e.aflat.size(); i++) {
    Flat &fl = e.aflat[i];
    const unsigned int ctV = (unsigned int)(fl.afVert.size() / 5);
    for (size_t k = 0; k < fl.auTri.size(); k++) if (fl.auTri[k] >= ctV) { fl.auTri.clear(); break; }
    fl.fTexMean = TexMean(fl.mat.strTexture);
  }
  e.bOk = e.asys.size() > 0 || e.aflat.size() > 0;
  return e;
};

BOOL Have(const char *strEffect) {
  Join();
  return us_bParticles && Load(strEffect).bOk;
};

// ---- what's running
struct TrailPoint { FLOAT3D v; FLOAT tm; };
struct Particle {
  FLOAT3D vPos, vVel;      // in its system's space (local: its axes, u; world: Sam's, m)
  FLOAT fAge, fLife, fSize, fRnd;
  FLOAT fRotC, fRotS;      // its turn facing the view: cosine, sine
  FLOAT afColour[4];
  BOOL bTrail;
  TrailPoint atp[MAX_TRAIL];
  INDEX ctTrail;
  FLOAT3D vChecked;        // (world) where its last ray against the world ended, and its age then
  FLOAT fChecked;
  BOOL bChecked;
  BOOL bRays;              // it looks for the world (a drop that'll leave a stain)
  BOOL bPredicted;         // (a world drop) its landing worked out once - fHitAt its age there (-1: none on its way)
  FLOAT fHitAt;
  FLOAT3D vHit, vHitN, vHitWay;
  FLOAT3D vBorn, vVelBorn;  // where it was born and how fast (its landing worked out from them)
};
struct Running {
  FLOAT fTime, fEmit;
  std::vector<INDEX> aiBurstsDone;
  std::vector<Particle> ap;
};
struct FlatRun { FLOAT fAlpha, fScaleAdd; BOOL bDead; };
struct Instance {
  INDEX iHandle;
  FLOAT fAge;
  FLOAT fGrow;                      // its shockwave's growth so far (x and z)
  BOOL bGrown;
  std::vector<FlatRun> afr;
  const Effect *pe;
  BOOL bOn;                         // spawned on something (its root's own place kept)
  FLOAT3D vAt, vRight, vUp, vFwd;   // its root in Sam's world: its axes as Sam's vectors
  BOOL bStopped;
  const Gradient *pgTrailLife;      // an override of its trails' colour over lifetime
  FLOAT fSizeMul, fBright, fRateMul;  // ours over ULTRAKILL's: its particles' size, brightness, birth rate (Boost)
  BOOL bTint, bTintAdd;             // its tinted systems' particles' colour: the surface's it's off (TintBy) - the lit
  FLOAT afTint[3], afTintAdd[3];    // ones', the added ones'
  std::vector<Running> arun;
  LightCache lc;                    // its light (D-025), read when stale and the frame's reads allow
  INDEX ctStainDrops;               // its drops that look for the world so far (us_iStainsPerBurst at most)
  BOOL bFloorFound;                 // the floor under it (one ray down, once): its drops that don't look for the world
  FLOAT fFloorY;                    // die going under it - not on through it all their life, their trails rays
  BOOL bView;                       // placed by the view each frame (FollowsView): built by the view itself, here
  FLOAT afL[3];                     // its light for this frame's build (its LightCache's, taken on this thread)
};
static std::vector<Instance> _ai;
static INDEX _iNextHandle = 1;
static ULONG _ctSpawned = 0, _ctParticles = 0, _ctDrawnQuads = 0, _ctRays = 0;
FLOAT us_fParticleRayHz = 30.0f;
INDEX us_bAddOverBack = TRUE;      // added effects over what's behind them in linear light, as ULTRAKILL's (Finish)
INDEX us_iUkLooks = 1;             // 1: the looks by ULTRAKILL's shaders (Particles.h); 0: as they were till 2026-12-03
INDEX us_bUkTrails = FALSE;        // (off: as the owner played the campaign - 2026-11-03) a shader with its tint alone (the trails' Additive): drawn by it (0: the material's own)

// a material's colour now: what ULTRAKILL's shader takes - or, us_bUkTrails 0, the material's own where they differ (the
// trails' shared Additive: _Color 1 left from another shader, its tint 0.25 x 2 - till 2026-10-27 drawn by the 1)
static const FLOAT *Colour(const Material &m) {
  return m.bWas && !us_bUkTrails && !us_iUkLooks ? m.afColourWas : m.afColour;
};
FLOAT us_fParticleHz = 120.0f;     // the particles worked out a second at most (0: every frame, as it was)   // drops' rays against the world a second (0: every frame, as it was)
static DOUBLE _tmLast = -1.0;   // (as drawn - gametime::Drawn)
static std::string _strLast = "none";
// tests: a shot this long after the next spawn of this effect (us_strTestShotOn, us_fTestShotOnIn)
CTString us_strTestShotOn = "";
FLOAT us_fTestShotOnIn = 0.1f;
static FLOAT _fShotRequest = 0.0f;

FLOAT ShotRequest(void) {
  const FLOAT f = _fShotRequest;
  _fShotRequest = 0.0f;
  return f;
};

static Instance *Find(INDEX iHandle) {
  for (size_t i = 0; i < _ai.size(); i++) if (_ai[i].iHandle == iHandle) return &_ai[i];
  return NULL;
};

static void Axes(Instance &in, const FLOAT3D &vAtIn, const FLOAT3D &vForwardIn, const FLOAT3D &vUpIn) {
  FLOAT3D vAt = vAtIn, vForward = vForwardIn, vUp = vUpIn;
  if (in.bOn) {
    // (under what it's on: its root's place and turn in that one's axes)
    FLOAT3D vF = vForwardIn, vU = vUpIn - vForwardIn * (vUpIn % vForwardIn);
    vF.SafeNormalize();
    vU.SafeNormalize();
    const FLOAT3D vR = vF * vU;
    const FLOAT *p = in.pe->afRootPos, *q = in.pe->afRootRot;
    vAt = vAtIn + (vR * p[0] + vU * p[1] + vF * p[2]) * U;
    const FLOAT afZ[3] = { 0, 0, 1 }, afY[3] = { 0, 1, 0 };
    FLOAT afFz[3], afFy[3];
    QRotate(q, afZ, afFz);
    QRotate(q, afY, afFy);
    vForward = vR * afFz[0] + vU * afFz[1] + vF * afFz[2];
    vUp = vR * afFy[0] + vU * afFy[1] + vF * afFy[2];
  }
  in.vAt = vAt;
  in.vFwd = vForward;
  in.vFwd.SafeNormalize();
  in.vUp = vUp - in.vFwd * (vUp % in.vFwd);
  if (in.vUp.Length() < 0.001f) in.vUp = FLOAT3D(0, 1, 0) - in.vFwd * in.vFwd(2);
  in.vUp.SafeNormalize();
  // (its x right of its z ahead and y up: in Sam's right-handed world, ahead x up)
  in.vRight = in.vFwd * in.vUp;
  in.vRight.SafeNormalize();
};

static INDEX SpawnAs(const char *strEffect, const FLOAT3D &vAt, const FLOAT3D &vForward, const FLOAT3D &vUp, BOOL bOn) {
  Join();
  if (!us_bParticles) return 0;
  const Effect &e = Load(strEffect);
  if (!e.bOk) return 0;
  // (no more than 64 at once: the oldest goes)
  if (_ai.size() >= 64) _ai.erase(_ai.begin());
  Instance in;
  in.iHandle = _iNextHandle++;
  in.pe = &e;
  in.bStopped = FALSE;
  in.pgTrailLife = NULL;
  in.fSizeMul = in.fBright = in.fRateMul = 1.0f;
  in.bTint = in.bTintAdd = FALSE;
  for (INDEX k = 0; k < 3; k++) in.afTint[k] = in.afTintAdd[k] = 1.0f;
  in.ctStainDrops = 0;
  in.bFloorFound = FALSE;
  in.fFloorY = -1e9f;
  in.bOn = bOn;
  in.fAge = 0.0f;
  in.fGrow = 0.0f;
  in.bGrown = FALSE;
  in.bView = FALSE;
  in.afL[0] = in.afL[1] = in.afL[2] = 1.0f;
  for (size_t i = 0; i < e.aflat.size(); i++) {
    // (a sprite fades its colour's alpha; a mesh its _OpacScale, from 1)
    FlatRun fr = { e.aflat[i].bMesh ? 1.0f : e.aflat[i].mat.afColour[3], 0.0f, FALSE };
    in.afr.push_back(fr);
  }
  Axes(in, vAt, vForward, vUp);
  // (its lights)
  for (size_t i = 0; i < e.alights.size(); i++) {
    const Effect::LightDef &ld = e.alights[i];
    const FLOAT3D vL = in.vAt + (in.vRight * ld.afPos[0] + in.vUp * ld.afPos[1] + in.vFwd * ld.afPos[2]) * U;
    lights::Flash(vL, ld.afColour[0], ld.afColour[1], ld.afColour[2], ld.fRange, ld.fIntensity, ld.iFade, ld.fFade, ld.fLife);
  }
  in.arun.resize(e.asys.size());
  for (size_t i = 0; i < e.asys.size(); i++) {
    in.arun[i].fTime = -Eval(e.asys[i].cDelay, 0.0f, Rnd());
    in.arun[i].fEmit = 0.0f;
    in.arun[i].aiBurstsDone.assign(e.asys[i].abursts.size(), 0);
  }
  _ai.push_back(in);
  _ctSpawned++;
  _strLast = strEffect;
  if (us_strTestShotOn != "" && strncmp(strEffect, us_strTestShotOn.str_String, strlen(us_strTestShotOn.str_String)) == 0) {
    _fShotRequest = Max(us_fTestShotOnIn, 0.001f);
    us_strTestShotOn = "";
  }
  return in.iHandle;
};

INDEX Spawn(const char *strEffect, const FLOAT3D &vAt, const FLOAT3D &vForward, const FLOAT3D &vUp) {
  return SpawnAs(strEffect, vAt, vForward, vUp, FALSE);
};

INDEX SpawnOn(const char *strEffect, const FLOAT3D &vAt, const FLOAT3D &vForward, const FLOAT3D &vUp) {
  return SpawnAs(strEffect, vAt, vForward, vUp, TRUE);
};

void Move(INDEX iHandle, const FLOAT3D &vAt, const FLOAT3D &vForward, const FLOAT3D &vUp) {
  Join();
  Instance *pin = Find(iHandle);
  if (pin != NULL) Axes(*pin, vAt, vForward, vUp);
};

void FollowsView(INDEX iHandle) {
  Join();
  Instance *pin = Find(iHandle);
  if (pin != NULL) pin->bView = TRUE;
};

void Stop(INDEX iHandle) {
  Join();
  Instance *pin = Find(iHandle);
  if (pin != NULL) pin->bStopped = TRUE;
};

void Kill(INDEX iHandle) {
  Join();
  for (size_t i = 0; i < _ai.size(); i++) {
    if (_ai[i].iHandle == iHandle) { _ai.erase(_ai.begin() + i); return; }
  }
};

void Boost(INDEX iHandle, FLOAT fSize, FLOAT fBright, FLOAT fRate) {
  Join();
  Instance *pin = Find(iHandle);
  if (pin == NULL) return;
  pin->fSizeMul = fSize;
  pin->fBright = fBright;
  pin->fRateMul = fRate;
};

void SetTrailGradient(INDEX iHandle, const char *strName) {
  Join();
  Instance *pin = Find(iHandle);
  if (pin == NULL) return;
  // (none by that name, or one with no keys - its own: ULTRAKILL's normalSlideGradient is its trail's own colour over
  // lifetime, taken at its Awake; an empty one was white and whole - the slide's lines white wedges, 2026-10-26)
  std::map<std::string, Gradient>::const_iterator it = pin->pe->mapGradients.find(strName);
  const BOOL bHas = it != pin->pe->mapGradients.end() && (!it->second.aC.empty() || !it->second.aA.empty());
  pin->pgTrailLife = bHas ? &it->second : NULL;
};

// a point of the system's space (its axes, u) in the effect's root, then in Sam's world (m)
static FLOAT3D ToWorld(const Instance &in, const System &s, const FLOAT *af) {
  FLOAT afS[3] = { af[0] * s.afScale[0], af[1] * s.afScale[1], af[2] * s.afScale[2] }, afR[3];
  QRotate(s.afRot, afS, afR);
  for (INDEX k = 0; k < 3; k++) afR[k] += s.afPos[k];
  return in.vAt + (in.vRight * afR[0] + in.vUp * afR[1] + in.vFwd * afR[2]) * U;
};

static FLOAT3D DirToWorld(const Instance &in, const System &s, const FLOAT *af) {
  FLOAT afR[3];
  QRotate(s.afRot, af, afR);
  FLOAT3D v = in.vRight * afR[0] + in.vUp * afR[1] + in.vFwd * afR[2];
  v.SafeNormalize();
  return v;
};

static FLOAT SizeScale(const System &s) { return Max(Abs(s.afScale[0]), Max(Abs(s.afScale[1]), Abs(s.afScale[2]))); };

// One out of its shape (its ShapeModule: the shapes its effects use), in the system's space
static void Emit(Instance &in, const System &s, Running &run) {
  if ((INDEX)run.ap.size() >= s.ctMax) return;
  FLOAT afP[3] = { 0, 0, 0 }, afD[3] = { 0, 0, 1 };
  const FLOAT fArc = s.fArc * (3.14159265f / 180.0f);
  switch (s.iShape) {
    case 5: {   // box: anywhere in it, out along +z
      for (INDEX k = 0; k < 3; k++) afP[k] = Rnd() - 0.5f;
      break;
    }
    case 10: {  // circle: on the disc (radius thickness), out from its middle
      const FLOAT a = Rnd() * fArc, r = s.fRadius * (1.0f - s.fRadiusThickness * (1.0f - sqrtf(Rnd())));
      afD[0] = cosf(a); afD[1] = sinf(a); afD[2] = 0;
      afP[0] = afD[0] * r; afP[1] = afD[1] * r;
      break;
    }
    case 4: case 7: case 8: {   // cone: off its base, spread by its angle as far out as it starts
      const FLOAT a = Rnd() * fArc, f = 1.0f - s.fRadiusThickness * (1.0f - sqrtf(Rnd()));
      afP[0] = cosf(a) * s.fRadius * f; afP[1] = sinf(a) * s.fRadius * f;
      const FLOAT t = tanf(s.fAngle * (3.14159265f / 180.0f)) * f;
      afD[0] = cosf(a) * t; afD[1] = sinf(a) * t; afD[2] = 1.0f;
      break;
    }
    default: {  // sphere (2, 3: its upper half), out from its middle
      FLOAT x, y, z, l;
      do { x = Rnd() * 2 - 1; y = Rnd() * 2 - 1; z = Rnd() * 2 - 1; l = x * x + y * y + z * z; } while (l > 1.0f || l < 0.0001f);
      l = sqrtf(l);
      afD[0] = x / l; afD[1] = y / l; afD[2] = z / l;
      if ((s.iShape == 2 || s.iShape == 3) && afD[2] < 0) afD[2] = -afD[2];
      const FLOAT r = s.fRadius * (1.0f - s.fRadiusThickness * (1.0f - powf(Rnd(), 1.0f / 3.0f)));
      for (INDEX k = 0; k < 3; k++) afP[k] = afD[k] * r;
      break;
    }
  }
  // (its random direction)
  if (s.fRandomDir > 0.0f) {
    for (INDEX k = 0; k < 3; k++) afD[k] += (Rnd() * 2 - 1) * s.fRandomDir;
  }
  // through the shape's own transform
  FLOAT afSP[3] = { afP[0] * s.afShapeScale[0], afP[1] * s.afShapeScale[1], afP[2] * s.afShapeScale[2] }, afPos[3], afDir[3];
  QRotate(s.afShapeRot, afSP, afPos);
  for (INDEX k = 0; k < 3; k++) afPos[k] += s.afShapePos[k];
  QRotate(s.afShapeRot, afD, afDir);
  const FLOAT fL = sqrtf(afDir[0] * afDir[0] + afDir[1] * afDir[1] + afDir[2] * afDir[2]);
  if (fL > 0.0001f) for (INDEX k = 0; k < 3; k++) afDir[k] /= fL;
  Particle p;
  const FLOAT fT = s.fDuration > 0.0f ? Clamp(run.fTime / s.fDuration, 0.0f, 1.0f) : 0.0f;
  p.fRnd = Rnd();
  p.fLife = Max(Eval(s.cLifetime, fT, Rnd()), 0.01f);
  p.fAge = 0.0f;
  const FLOAT fSpeed = Eval(s.cSpeed, fT, Rnd());
  p.fSize = Eval(s.cSize, fT, Rnd()) * SizeScale(s);
  // (its turn at birth: the blades of grass, the splinters and the sparks of a hit any way round - all upright before
  // 2026-12-03, the line of the data not read)
  const FLOAT fRot = us_iUkLooks ? Eval(s.cRotation, fT, Rnd()) : 0.0f;
  p.fRotC = fRot != 0.0f ? cosf(fRot) : 1.0f;
  p.fRotS = fRot != 0.0f ? sinf(fRot) : 0.0f;
  Eval(s.colStart, fT, Rnd(), p.afColour);
  if (s.bTinted && s.amat[0].iBlend == B_ADD) {
    if (in.bTintAdd) for (INDEX k = 0; k < 3; k++) p.afColour[k] = in.afTintAdd[k];
  } else if (s.bTinted && in.bTint) {
    for (INDEX k = 0; k < 3; k++) p.afColour[k] = in.afTint[k];
  }
  if (s.bWorld) {
    p.vPos = ToWorld(in, s, afPos);
    p.vVel = DirToWorld(in, s, afDir) * (fSpeed * U);
  } else {
    p.vPos = FLOAT3D(afPos[0], afPos[1], afPos[2]);
    p.vVel = FLOAT3D(afDir[0], afDir[1], afDir[2]) * fSpeed;
  }
  p.vBorn = p.vPos;
  p.vVelBorn = p.vVel;
  p.bTrail = s.bTrail && Rnd() < s.fTrailRatio;
  p.ctTrail = 0;
  p.bChecked = FALSE;
  // (its rays spread over their period - a burst's 200 drops all at once were 200 rays in one frame: 60 ms on a kill)
  p.fChecked = us_fParticleRayHz > 0.0f ? -Rnd() / us_fParticleRayHz : 0.0f;
  // (a drop that won't leave a stain doesn't look for the world: it falls on, unseen under the floor - half the rays)
  ReadStain();
  p.bRays = !s.bCollide || !_sd.bOk || Rnd() < _sd.fChance;
  // (stains as big as they are now want far fewer: no more than us_iStainsPerBurst a burst look for the world)
  if (s.bCollide && p.bRays) {
    if (in.ctStainDrops >= us_iStainsPerBurst) p.bRays = FALSE;
    else in.ctStainDrops++;
  }
  p.bPredicted = FALSE;
  p.fHitAt = -1.0f;
  run.ap.push_back(p);
  _ctParticles++;
};

static FLOAT3D WorldOf(const Instance &in, const System &s, const Particle &p) {
  if (s.bWorld) return p.vPos;
  const FLOAT af[3] = { p.vPos(1), p.vPos(2), p.vPos(3) };
  return ToWorld(in, s, af);
};

// The frame: each system's time, its emission, its particles moved
// A world drop's landing, once: its path a parabola (its gravity as born), a few rays along it to the end of its life
// (the first hit: where and when; a drop of ULTRAKILL's otherwise looked for the world 30 times a second all its flight -
// 200 a kill, 0.2 ms a ray on Sam's maps: the frames the owner felt. Those were rays with no origin - each of the level's
// entities looked at; from the sectors their start is in, 6 us: Sweep.h's CastFrom, 2026-10-27). Rays used.
// The parabola from its birth, however late its turn (a horde's bursts wait for the step's rays, their drops falling on
// meanwhile: from where one was by then - maybe under the floor - its landing was missed; its stain is laid late now if
// need be). A stretch that starts in the world's matter (a drop born in the floor, a burst under it) isn't looked along:
// in a fight with the horde 1.5-2.5 thousand of them in 12 s, each a ray with no origin (190 us) - none met a thing
// (2026-10-27)
static INDEX Predict(CWorld &wo, const System &s, Particle &p, FLOAT fGravity) {
  static const FLOAT afT[5] = { 0.08f, 0.2f, 0.4f, 0.7f, 1.2f };
  const FLOAT fG = Eval(s.cGravity, 0.0f, p.fRnd) * fGravity * U;
  FLOAT3D vFrom = p.vBorn;
  FLOAT tFrom = 0.0f;
  INDEX ct = 0;
  p.bPredicted = TRUE;
  for (INDEX i = 0; i < 5 && tFrom < p.fLife; i++) {
    const FLOAT tTo = Min(afT[i], p.fLife);
    const FLOAT3D vTo = p.vBorn + p.vVelBorn * tTo + FLOAT3D(0, -0.5f * fG * tTo * tTo, 0);
    const FLOAT fLen = (vTo - vFrom).Length();
    BOOL bInNone = FALSE;
    CEntity *penFrom = fLen > 0.0001f ? sweep::CastFrom(vFrom, &bInNone) : NULL;
    if (fLen > 0.0001f && !bInNone) {
      CCastRay cr(penFrom, vFrom, vTo);
      cr.cr_ttHitModels = CCastRay::TT_NONE;
      cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
      cr.cr_bPhysical = TRUE;
      wo.CastRay(cr);
      ct++;
      _ctRays++;
      if (cr.cr_penHit != NULL) {
        p.fHitAt = tFrom + (tTo - tFrom) * Clamp(cr.cr_fHitDistance / fLen, 0.0f, 1.0f);
        p.vHit = cr.cr_vHit;
        p.vHitWay = vTo - vFrom;
        p.vHitN = cr.cr_pbpoBrushPolygon != NULL ? (FLOAT3D &)cr.cr_pbpoBrushPolygon->bpo_pbplPlane->bpl_plAbsolute
          : FLOAT3D(0, 0, 0);
        if (cr.cr_pbpoBrushPolygon != NULL) {
          p.vHitN.SafeNormalize();
          if ((p.vHitN % p.vHitWay) > 0.0f) p.vHitN = -p.vHitN;
        }
        return ct;
      }
    }
    vFrom = vTo;
    tFrom = tTo;
  }
  return ct;
};

// the drops' rays a step at most (the rest wait a step - their next ray from where the last one ended covers it)
INDEX us_iParticleRays = 12;
INDEX us_iStainsPerBurst = 16;   // a burst's drops that look for the world (stains) at most
INDEX us_bDropPredict = TRUE;   // world drops' landings worked out once at birth (0: rays all their flight, as before)
static INDEX _ctRaysLeft = 0;

static void Simulate(CWorld &wo, FLOAT dt) {
  _ctRaysLeft = us_iParticleRays > 0 ? us_iParticleRays : 1000000;
  for (INDEX iIn = (INDEX)_ai.size() - 1; iIn >= 0; iIn--) {
    Instance &in = _ai[iIn];
    BOOL bAlive = FALSE;
    for (size_t is = 0; is < in.pe->asys.size(); is++) {
      const System &s = in.pe->asys[is];
      Running &run = in.arun[is];
      const FLOAT tmPrev = run.fTime;
      run.fTime += dt;
      const BOOL bPlaying = !in.bStopped && run.fTime >= 0.0f && (s.bLoop || run.fTime <= s.fDuration);
      if (bPlaying) {
        // its rate
        const FLOAT fT = s.fDuration > 0.0f ? fmodf(Max(run.fTime, 0.0f), s.fDuration) / s.fDuration : 0.0f;
        run.fEmit += Eval(s.cRate, fT, Rnd()) * dt * in.fRateMul;
        while (run.fEmit >= 1.0f) { run.fEmit -= 1.0f; Emit(in, s, run); }
        // its bursts (each cycle of a looping one again)
        const FLOAT fCycle = s.bLoop && s.fDuration > 0.0f ? fmodf(Max(run.fTime, 0.0f), s.fDuration) : run.fTime;
        const FLOAT fPrevCycle = s.bLoop && s.fDuration > 0.0f ? fmodf(Max(tmPrev, 0.0f), s.fDuration) : tmPrev;
        for (size_t ib = 0; ib < s.abursts.size(); ib++) {
          const Burst &b = s.abursts[ib];
          if (s.bLoop && fCycle < fPrevCycle) run.aiBurstsDone[ib] = 0;
          while (run.aiBurstsDone[ib] < Max(b.ctCycles, (INDEX)1) &&
            fCycle >= b.fTime + run.aiBurstsDone[ib] * b.fInterval) {
            run.aiBurstsDone[ib]++;
            if (Rnd() <= b.fProbability) for (INDEX k = 0; k < (INDEX)b.fCount; k++) Emit(in, s, run);
          }
        }
        bAlive = TRUE;
      } else if (!in.bStopped && run.fTime < 0.0f) {
        bAlive = TRUE;
      }
      // its particles
      const FLOAT fGravity = GRAVITY;
      for (INDEX ip = (INDEX)run.ap.size() - 1; ip >= 0; ip--) {
        Particle &p = run.ap[ip];
        p.fAge += dt;
        if (p.fAge >= p.fLife) { run.ap.erase(run.ap.begin() + ip); continue; }
        // (a drop that doesn't look for the world: gone under the floor below its burst - one ray for the burst, once)
        if (s.bCollide && (!p.bRays || (p.bPredicted && p.fHitAt < 0.0f))) {
          if (!in.bFloorFound) {
            in.bFloorFound = TRUE;
            // (a burst in the world's matter - under a floor: none found, its drops gone by their age)
            BOOL bInNone = FALSE;
            CEntity *penFrom = sweep::CastFrom(in.vAt + FLOAT3D(0, 0.5f, 0), &bInNone);
            if (!bInNone) {
              CCastRay cr(penFrom, in.vAt + FLOAT3D(0, 0.5f, 0), in.vAt - FLOAT3D(0, 30.0f, 0));
              cr.cr_ttHitModels = CCastRay::TT_NONE;
              cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
              cr.cr_bPhysical = TRUE;
              wo.CastRay(cr);
              _ctRays++;
              if (cr.cr_penHit != NULL) in.fFloorY = cr.cr_vHit(2);
            }
          }
          // (and a second at most: one that looks for nothing would fly on into the distance, its trail a line)
          if (WorldOf(in, s, p)(2) < in.fFloorY || p.fAge > us_fBlindDropLife) {
            run.ap.erase(run.ap.begin() + ip);
            continue;
          }
        }
        // (a world drop: its landing worked out once, when the step's rays allow; there - its stain, gone)
        if (s.bCollide && s.bWorld && p.bRays && us_bDropPredict) {
          if (!p.bPredicted && _ctRaysLeft >= 5) _ctRaysLeft -= Predict(wo, s, p, fGravity);
          if (p.bPredicted && p.fHitAt >= 0.0f && p.fAge >= p.fHitAt) {
            if (p.vHitN.Length() > 0.5f) AddStain(p.vHit, p.vHitN, p.vHitWay);
            run.ap.erase(run.ap.begin() + ip);
            continue;
          }
        }
        const FLOAT fG = Eval(s.cGravity, p.fAge / p.fLife, p.fRnd) * fGravity;
        const FLOAT3D vOld = WorldOf(in, s, p);
        const FLOAT3D vOldLocal = p.vPos;
        if (s.bWorld) {
          p.vVel += FLOAT3D(0, -1, 0) * (fG * U * dt);
          p.vPos += p.vVel * dt;
        } else {
          // (down in its own axes)
          const FLOAT3D vDownW = FLOAT3D(0, -1, 0);
          const FLOAT3D vDownL(vDownW % in.vRight, vDownW % in.vUp, vDownW % in.vFwd);
          p.vVel += vDownL * (fG * dt);
          p.vPos += p.vVel * dt;
        }
        const FLOAT3D vNew = WorldOf(in, s, p);
        // drops on the world: gone - a ray from where the last one ended, us_fParticleRayHz times a second (not every
        // frame: thousands of drops at a high frame rate were hundreds of thousands of rays a second)
        if (s.bCollide && !p.bChecked) {
          p.vChecked = vOld;
          p.bChecked = TRUE;
        }
        const BOOL bRayNow = us_fParticleRayHz <= 0.0f || p.fAge - p.fChecked >= 1.0f / us_fParticleRayHz ||
          p.fAge + dt >= p.fLife;
        if (s.bCollide && p.bRays && !(s.bWorld && us_bDropPredict) && bRayNow && _ctRaysLeft > 0 &&
          (vNew - p.vChecked).Length() > 0.0001f) {
          _ctRaysLeft--;
          // (from in the world's matter - a drop born in a wall: no ray, none sees out of it)
          BOOL bInNone = FALSE;
          CEntity *penFrom = sweep::CastFrom(p.vChecked, &bInNone);
          const FLOAT3D vFrom = p.vChecked;
          p.vChecked = vNew;
          p.fChecked = p.fAge;
          if (!bInNone) {
            CCastRay cr(penFrom, vFrom, vNew);
            _ctRays++;
            cr.cr_ttHitModels = CCastRay::TT_NONE;
            cr.cr_bHitPortals = cr.cr_bHitTranslucentPortals = FALSE;
            cr.cr_bPhysical = TRUE;
            wo.CastRay(cr);
            if (cr.cr_penHit != NULL) {
              // (on a polygon of the world: maybe a stain)
              if (cr.cr_pbpoBrushPolygon != NULL) {
                FLOAT3D vN = (FLOAT3D &)cr.cr_pbpoBrushPolygon->bpo_pbplPlane->bpl_plAbsolute;
                vN.SafeNormalize();
                if ((vN % (cr.cr_vTarget - cr.cr_vOrigin)) > 0.0f) vN = -vN;
                AddStain(cr.cr_vHit, vN, cr.cr_vTarget - cr.cr_vOrigin);
              }
              run.ap.erase(run.ap.begin() + ip);
              continue;
            }
          }
        }
        // its trail: a point every so far it goes (world), the old ones gone by its lifetime
        if (p.bTrail) {
          const FLOAT fTrailLife = Max(Eval(s.cTrailLifetime, p.fAge / p.fLife, p.fRnd) * p.fLife, 0.001f);
          const FLOAT tmNow = p.fAge;
          INDEX iKeep = 0;
          for (INDEX k = 0; k < p.ctTrail; k++) if (tmNow - p.atp[k].tm <= fTrailLife) p.atp[iKeep++] = p.atp[k];
          p.ctTrail = iKeep;
          // (a trail in its system's own space - Unity's trails' worldSpace off: it goes along with the effect - its points
          // as the particle's own; the slide's sparks' were left behind in the world: metres of them under the camera)
          const BOOL bLocal = !s.bWorld && !s.bTrailWorld;
          const FLOAT3D vHere = bLocal ? p.vPos : vNew;
          const FLOAT fMinDist = bLocal ? s.fTrailMinDist : s.fTrailMinDist * U * SizeScale(s);
          if (p.ctTrail == 0 || (vHere - p.atp[p.ctTrail - 1].v).Length() >= fMinDist) {
            // (its last us_iTrailPoints points: full - the oldest gone, the trail a tail; thinned to keep its length, a
            // fast drop's ran from its birth - lines across the field, the owner saw)
            const INDEX ctCap = Clamp(us_iTrailPoints, (INDEX)4, (INDEX)MAX_TRAIL);
            while (p.ctTrail >= ctCap) {
              for (INDEX k = 1; k < p.ctTrail; k++) p.atp[k - 1] = p.atp[k];
              p.ctTrail--;
            }
            p.atp[p.ctTrail].v = p.ctTrail == 0 ? (bLocal ? vOldLocal : vOld) : vHere;
            p.atp[p.ctTrail].tm = tmNow;
            p.ctTrail++;
          }
        }
      }
      if (run.ap.size() > 0) bAlive = TRUE;
    }
    // its sprites and meshes: a PhysicalShockwave's growth (then all its faders fade by its speed / 10); ScaleNFade
    const Effect &e = *in.pe;
    in.fAge += dt;
    BOOL bFadeNow = TRUE;
    if (e.fGrowSpeed > 0.0f) {
      // (it grows on as it fades - its Update grows it every frame: to 12, then fading on out to ~22; ours stopped at 12,
      // the owner: "ULTRAKILL's wave goes out further")
      in.fGrow += e.fGrowSpeed * dt;
      if (e.afRootScale[0] + in.fGrow > e.fGrowMax || e.afRootScale[2] + in.fGrow > e.fGrowMax) in.bGrown = TRUE;
      bFadeNow = in.bGrown;
    }
    for (size_t k = 0; k < in.afr.size(); k++) {
      FlatRun &fr = in.afr[k];
      if (fr.bDead) continue;
      const Flat &fl = e.aflat[k];
      const BOOL bFade = e.fGrowSpeed > 0.0f ? TRUE : fl.bFade;
      const FLOAT fSpeed = e.fGrowSpeed > 0.0f ? e.fGrowSpeed / 10.0f : fl.fFadeSpeed;
      if (bFadeNow) {
        fr.fScaleAdd += fl.fScaleSpeed * dt;
        if (bFade && fSpeed > 0.0f && in.fAge >= fl.fFadeDelay) {
          if (fr.fAlpha <= 0.0f) fr.bDead = TRUE;
          else fr.fAlpha = Max(fr.fAlpha - fSpeed * dt, 0.0f);
        }
      }
      // (none past 10 s: its RemoveOnTime, its GetDestroyed)
      if (in.fAge > 10.0f) fr.bDead = TRUE;
      if (!fr.bDead) bAlive = TRUE;
    }
    if (!bAlive) _ai.erase(_ai.begin() + iIn);
  }
};

// ---- drawing
struct Tex { BOOL bTried, bOk; INDEX w, h; std::vector<UBYTE> aub; unsigned int uGL; ULONG ulGeneration; BOOL bMean; FLOAT fMean; };
static std::map<std::string, Tex> _mapTex;

// a texture's texels read (once; nothing made in GL)
static Tex &TexRead(const std::string &str) {
  Tex &t = _mapTex[str];
  if (!t.bTried) {
    t.bTried = TRUE;
    t.bOk = tga::Read(_fnmApplicationPath + CTString("Mods\\UltraSam\\Particles\\") + str.c_str() + ".tga", t.w, t.h, t.aub);
    t.uGL = 0;
    t.ulGeneration = 0;
  }
  return t;
};

static unsigned int TexGL(const std::string &str) {
  if (str.empty()) return 0;
  Tex &t = TexRead(str);
  if (!t.bOk) return 0;
  if (t.uGL == 0 || t.ulGeneration != vmdraw::Generation()) {
    t.uGL = vmdraw::MakeTexture(t.w, t.h, &t.aub[0], true);
    t.ulGeneration = vmdraw::Generation();
  }
  return t.uGL;
};

// a texture's texels on the whole: their colour times their alpha - what a texel of it adds, drawn added (1: none read)
static FLOAT TexMean(const std::string &str) {
  if (str.empty()) return 1.0f;
  Tex &t = TexRead(str);
  if (!t.bOk || t.aub.empty()) return 1.0f;
  if (!t.bMean) {
    double d = 0.0;
    const size_t ct = t.aub.size() / 4;
    for (size_t i = 0; i < ct; i++) {
      const UBYTE *p = &t.aub[i * 4];
      d += (p[0] + p[1] + p[2]) / 3.0 * p[3];
    }
    t.fMean = ct > 0 ? (FLOAT)(d / (ct * 255.0 * 255.0)) : 1.0f;
    t.bMean = TRUE;
  }
  return t.fMean;
};

// (a picture this bright: a light of 1)
static const FLOAT LIGHT_MIDDLE = 0.40f;

void LightOfPixels(const UBYTE *aub, INDEX ct, FLOAT *afLight) {
  FLOAT af[3] = { 0, 0, 0 };
  for (INDEX i = 0; i < ct; i++) for (INDEX k = 0; k < 3; k++) af[k] += aub[i * 4 + k];
  for (INDEX k = 0; k < 3; k++) af[k] /= 255.0f * ct;
  const FLOAT fLum = (af[0] + af[1] + af[2]) / 3.0f, fGain = Clamp(fLum / LIGHT_MIDDLE, 0.22f, 1.25f);
  for (INDEX k = 0; k < 3; k++) afLight[k] = fGain * (0.5f + 0.5f * (fLum > 0.001f ? af[k] / fLum : 1.0f));
};

// A floor's texture on the whole (read once a texture), its layer's own colour on it.
struct FloorMean { CTString strName; BOOL bOk; FLOAT af[3]; };
static std::map<const CTextureData *, FloorMean> _mapFloors;
static CTString _strTint = "none";

static BOOL FloorColour(const CBrushPolygon *pbpo, FLOAT *af) {
  if (pbpo == NULL) return FALSE;
  const CBrushPolygonTexture &bpt = pbpo->bpo_abptTextures[0];
  CTextureData *ptd = (CTextureData *)((CBrushPolygonTexture &)bpt).bpt_toTexture.GetData();
  if (ptd == NULL) return FALSE;
  const CTString strName = CTString(ptd->GetName());
  FloorMean &fm = _mapFloors[ptd];
  if (fm.strName != strName) {
    const DOUBLE dStart = realtime::Now();
    fm.strName = strName;
    fm.bOk = vmdraw::TextureMean(chunks::SamTexture(ptd), fm.af);
    _strTint = CTString(0, "%s: %.2f %.2f %.2f, read in %.2f ms", strName.str_String, fm.bOk ? fm.af[0] : -1.0f,
      fm.bOk ? fm.af[1] : -1.0f, fm.bOk ? fm.af[2] : -1.0f, (FLOAT)((realtime::Now() - dStart) * 1000.0));
    // (not in GL yet: asked again)
    if (!fm.bOk) fm.strName = "";
  }
  if (!fm.bOk) return FALSE;
  const COLOR col = bpt.s.bpt_colColor;
  af[0] = fm.af[0] * ((col >> 24) & 255) / 255.0f;
  af[1] = fm.af[1] * ((col >> 16) & 255) / 255.0f;
  af[2] = fm.af[2] * ((col >> 8) & 255) / 255.0f;
  return af[0] + af[1] + af[2] > 0.03f;
};

// The light ULTRAKILL's Sprites/Diffuse gets of the floor's it's over, facing the eye: its own frames of a slide on grass -
// the blades 0.3 to 0.6 of the grass, most 0.42, their colour 0.8 of its texture (2026-12-03)
static const FLOAT SPRITE_LIT = 0.52f;

void TintBy(INDEX iHandle, const CBrushPolygon *pbpo, FLOAT fOfTexture) {
  Join();
  Instance *pin = Find(iHandle);
  if (pin == NULL || !us_iUkLooks) return;
  FLOAT af[3] = { 1.0f, 1.0f, 1.0f };
  const BOOL bHas = FloorColour(pbpo, af);
  // (the lit ones: their hue from the texture, their brightness from the picture where they are - it has the texture's
  // in it already, Quads takes it without its tint)
  const FLOAT fMean = bHas ? (af[0] + af[1] + af[2]) / 3.0f : 1.0f;
  pin->bTint = TRUE;
  pin->bTintAdd = bHas;
  for (INDEX k = 0; k < 3; k++) {
    pin->afTint[k] = Clamp((bHas ? af[k] / fMean : 1.0f) * LIGHT_MIDDLE * fOfTexture * SPRITE_LIT, 0.0f, 1.0f);
    pin->afTintAdd[k] = Clamp(af[k] * fOfTexture, 0.0f, 1.0f);
  }
};

// the square of Sam's picture round v read for its light: LIGHT_SIDE pixels a side, GL's place of it (from the bottom
// left); FALSE - off the screen
static const INDEX LIGHT_SIDE = 9;
static BOOL SquareAt(CDrawPort *pdp, CAnyProjection3D &apr, const FLOAT3D &v, int &iX, int &iY) {
  FLOAT3D vS;
  apr->ProjectCoordinate(v, vS);
  if (vS(3) >= 0.0f) return FALSE;
  const FLOAT fX = vS(1), fY = vS(2);
  if (fX < LIGHT_SIDE || fY < LIGHT_SIDE || fX >= pdp->GetWidth() - LIGHT_SIDE || fY >= pdp->GetHeight() - LIGHT_SIDE) {
    return FALSE;
  }
  iX = pdp->dp_MinI + (int)fX - LIGHT_SIDE / 2;
  iY = pdp->dp_Raster->ra_Height - 1 - (pdp->dp_MinJ + pdp->GetHeight() - (int)fY) - LIGHT_SIDE / 2;
  return TRUE;
};

// its light where it is on the screen (Sam's picture around it: D-025); FALSE - off the screen
static BOOL LightAt(CDrawPort *pdp, CAnyProjection3D &apr, const FLOAT3D &v, FLOAT *afLight) {
  int iX, iY;
  if (!SquareAt(pdp, apr, v, iX, iY)) return FALSE;
  UBYTE aub[LIGHT_SIDE * LIGHT_SIDE * 4];
  if (!vmdraw::ReadRGBA(iX, iY, LIGHT_SIDE, LIGHT_SIDE, aub)) return FALSE;
  LightOfPixels(aub, LIGHT_SIDE * LIGHT_SIDE, afLight);
  return TRUE;
};

BOOL ScreenLight(CDrawPort *pdp, CAnyProjection3D &apr, const FLOAT3D &v, FLOAT *afLight) {
  afLight[0] = afLight[1] = afLight[2] = 1.0f;
  return LightAt(pdp, apr, v, afLight);
};

INDEX us_iLightReads = 2;
INDEX us_iLightEvery = 8;
static ULONG _ulReadsFrame = 0;
static INDEX _ctReadsLeft = 0;
static FLOAT _afLightLast[3] = { 1, 1, 1 };
static ULONG _ctReadsSaved = 0;

BOOL TakeRead(void) {
  if (us_iLightReads <= 0) return TRUE;
  const ULONG ulFrame = perf::Frame();
  if (ulFrame != _ulReadsFrame) {
    _ulReadsFrame = ulFrame;
    _ctReadsLeft = us_iLightReads;
  }
  if (_ctReadsLeft <= 0) return FALSE;
  _ctReadsLeft--;
  return TRUE;
};

static BOOL OnScreenWH(CAnyProjection3D &apr, const FLOAT3D &v, PIX pixW, PIX pixH) {
  FLOAT3D vS;
  apr->ProjectCoordinate(v, vS);
  return vS(3) < 0.0f && vS(1) >= 0.0f && vS(2) >= 0.0f && vS(1) < pixW && vS(2) < pixH;
};

static BOOL OnScreen(CDrawPort *pdp, CAnyProjection3D &apr, const FLOAT3D &v) {
  return OnScreenWH(apr, v, pdp->GetWidth(), pdp->GetHeight());
};

INDEX us_bLightAsync = TRUE;

BOOL Async(void) { return us_bLightAsync && vmdraw::AsyncReady(); };

BOOL CachedLight(CDrawPort *pdp, CAnyProjection3D &apr, const FLOAT3D &v, LightCache &lc, FLOAT *afLight) {
  if (us_iLightReads <= 0) return LightAt(pdp, apr, v, afLight);
  const ULONG ulFrame = perf::Frame();
  // (without the stall: its last ask's answer, once come)
  if (lc.ulAsk != 0) {
    UBYTE aub[LIGHT_SIDE * LIGHT_SIDE * 4];
    const int iAnswer = vmdraw::AsyncResult(lc.ulAsk, aub, sizeof(aub));
    if (iAnswer != 0) lc.ulAsk = 0;
    if (iAnswer > 0) {
      LightOfPixels(aub, LIGHT_SIDE * LIGHT_SIDE, lc.af);
      for (INDEX k = 0; k < 3; k++) _afLightLast[k] = lc.af[k];
      lc.bHas = TRUE;
      lc.ulFrame = ulFrame;
    }
  }
  const BOOL bStale = !lc.bHas || ulFrame - lc.ulFrame >= (ULONG)Max(us_iLightEvery, (INDEX)1);
  const BOOL bSeen = OnScreen(pdp, apr, v);
  if (bStale && bSeen && lc.ulAsk == 0 && TakeRead()) {
    int iX, iY;
    if (Async()) {
      // (asked now, answered a frame or two later; none to ask - the frame's buffers full: as it was)
      if (SquareAt(pdp, apr, v, iX, iY)) lc.ulAsk = vmdraw::AsyncRead(iX, iY, LIGHT_SIDE, LIGHT_SIDE);
    } else {
      FLOAT af[3] = { 1, 1, 1 };
      if (LightAt(pdp, apr, v, af)) {
        for (INDEX k = 0; k < 3; k++) lc.af[k] = _afLightLast[k] = af[k];
        lc.bHas = TRUE;
        lc.ulFrame = ulFrame;
      }
    }
  } else if (bSeen) {
    _ctReadsSaved++;
  }
  if (lc.bHas) {
    for (INDEX k = 0; k < 3; k++) afLight[k] = lc.af[k];
    return TRUE;
  }
  if (!bSeen) return FALSE;
  for (INDEX k = 0; k < 3; k++) afLight[k] = _afLightLast[k];
  return TRUE;
};

static const INDEX _aiBlendGL[6] = { -1, 1, 2, 3, 7, 5 };

// a multiplied double's texture: its colour and alpha times the material's (Unity's shader then: twice that times the
// particle's colour, towards 0.5 - nothing - as the alpha with the particle's goes; drawn so, VmDraw's 7)
static unsigned int TexMul2(const std::string &str, const FLOAT *afMat) {
  if (str.empty()) return 0;
  char ach[160];
  _snprintf(ach, sizeof(ach), "%s|mul2|%.3f|%.3f|%.3f|%.3f", str.c_str(), afMat[0], afMat[1], afMat[2], afMat[3]);
  Tex &t = _mapTex[ach];
  if (!t.bTried) {
    t.bTried = TRUE;
    t.uGL = 0;
    t.ulGeneration = 0;
    t.bOk = tga::Read(_fnmApplicationPath + CTString("Mods\\UltraSam\\Particles\\") + str.c_str() + ".tga", t.w, t.h, t.aub);
    if (t.bOk) {
      for (size_t i = 0; i + 3 < t.aub.size(); i += 4) {
        for (INDEX k = 0; k < 4; k++) {
          t.aub[i + k] = (UBYTE)Clamp(t.aub[i + k] * afMat[k] + 0.5f, 0.0f, 255.0f);
        }
      }
    }
  }
  if (!t.bOk) return 0;
  if (t.uGL == 0 || t.ulGeneration != vmdraw::Generation()) {
    t.uGL = vmdraw::MakeTexture(t.w, t.h, &t.aub[0], true);
    t.ulGeneration = vmdraw::Generation();
  }
  return t.uGL;
};

struct Batch {
  std::vector<float> afPos, afUV;
  std::vector<UBYTE> aubCol;
  std::vector<unsigned int> auIdx;
  void Clear(void) { afPos.clear(); afUV.clear(); aubCol.clear(); auIdx.clear(); };
  void Vertex(const FLOAT3D &v, FLOAT u, FLOAT t, const FLOAT *afC) {
    afPos.push_back(v(1)); afPos.push_back(v(2)); afPos.push_back(v(3));
    afUV.push_back(u); afUV.push_back(t);
    for (INDEX k = 0; k < 4; k++) aubCol.push_back((UBYTE)Clamp(afC[k] * 255.0f, 0.0f, 255.0f));
  };
};

// The frame's pieces: a batch each, drawn with one material - built first (here, or on the helper thread while Sam
// draws his world: Helper.h), drawn after, here, in their order. Each was a flush of a batch built a piece at a time.
enum PieceKind { PK_MAT = 0, PK_STAINS };
// (what a piece's points are - for the tests' check of the helper's build against this view's: points of the world
// (stains, sprites, meshes), quads facing the view (their middle the particle's place), ribbons' pairs (their middle
// the trail's point))
enum PieceShape { SH_WORLD = 0, SH_QUADS, SH_RIBBONS };
struct Piece {
  INDEX iKind, iShape;
  const Material *pm;   // (PK_MAT) its material - its effect's own, read once and kept
  BOOL bAlpha1;         // (a sprite's) its material's alpha taken as 1: its own alpha is what fades
  BOOL bPred;           // built by the view predicted (the frame before's): drawn through the delta to this one's
  BOOL bLast;           // the slam's ring (its material's queue 5000): after all of ours in the world (DrawLast), VmDraw's 8
};
struct Pieces {
  std::vector<Piece> apc;
  std::vector<Batch> ab;   // (kept from frame to frame: their room grown once)
  size_t ct;
  Pieces() : ct(0) {};
  void Clear(void) { ct = 0; };
  // a new piece, its batch empty (none kept past the next one's opening: the batches may move)
  Batch &Open(INDEX iKind, INDEX iShape, const Material *pm, BOOL bAlpha1, BOOL bPred) {
    if (ab.size() <= ct) {
      ab.resize(ct + 1);
      apc.resize(ct + 1);
    }
    Piece &pc = apc[ct];
    pc.iKind = iKind;
    pc.iShape = iShape;
    pc.pm = pm;
    pc.bAlpha1 = bAlpha1;
    pc.bPred = bPred;
    pc.bLast = FALSE;
    Batch &b = ab[ct++];
    b.Clear();
    return b;
  };
  // (the last opened: gone if nothing was built into it - a flush of none)
  void Close(void) { if (ct > 0 && ab[ct - 1].auIdx.empty()) ct--; };
};
static Pieces _pcsJob, _pcsHere, _pcsTest;

static void FlushBatch(const Batch &b, const float *afProj, const float *afRange, const Material &m, BOOL bLast = FALSE) {
  const unsigned int uTex = m.iBlend == B_MUL2 ? TexMul2(m.strTexture, Colour(m)) : TexGL(m.strTexture);
  if (m.iBlend == B_TEST) vmdraw::SetCutoff(m.fCutoff);
  vmdraw::DrawWorld(afProj, afRange, uTex, &b.afPos[0], &b.afUV[0], &b.aubCol[0], (int)b.afPos.size() / 3, &b.auIdx[0],
    (int)b.auIdx.size(), bLast ? 8 : _aiBlendGL[m.iBlend]);
};

// A build's cull. By the view's own projection: as ever (exact). By the one predicted - the frame before's, the helper
// thread's: its spheres grown by what this frame's view may have turned and moved since. A point D m off the eye goes
// at most a chord (2 sin(turn/2)) of D + the move, and the move: what this view sees, all of it built (its turn or move
// past these - built here again). bNone: none culled (tests).
struct Cull { FLOAT fGrow, fChord; BOOL bNone; };
static const Cull CULL_EXACT = { 0.0f, 0.0f, FALSE };

static inline BOOL Culled(CAnyProjection3D &aprC, const Cull &cull, const FLOAT3D &vView, FLOAT fRadius) {
  if (cull.bNone) return FALSE;
  if (cull.fGrow > 0.0f || cull.fChord > 0.0f) fRadius += cull.fGrow + vView.Length() * cull.fChord;
  return aprC->TestSphereToFrustum(vView, fRadius) < 0;
};

// a colour by its blend: premultiplied ones carry their alpha in their colour; lit ones (not added: D-025) by the light
FLOAT ToLinear(FLOAT c) { return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f); };
FLOAT ToScreen(FLOAT c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * powf(c, 1.0f / 2.4f) - 0.055f; };

static void Finish(FLOAT *af, const Material &m, const FLOAT *afLight) {
  // (a multiplied double: the material's colour is in its texture; the scene under it is lit already)
  if (m.iBlend == B_MUL2) return;
  const FLOAT *afMat = Colour(m);
  for (INDEX k = 0; k < 4; k++) af[k] *= afMat[k];
  if (m.iBlend != B_ADD) for (INDEX k = 0; k < 3; k++) af[k] *= afLight[k];
  if (m.iBlend == B_PREMUL) for (INDEX k = 0; k < 3; k++) af[k] *= af[3];
  // (added ones: ULTRAKILL adds in linear light over what's behind them - a faint one still shows on the dark. Sam's
  // picture is the screen's: the colour that puts what's behind where its adding would - its brightness back from our
  // read of its light, 0.4 of it (none read: 1, a middling 0.4). Over black the same as the colour alone; over Sam's
  // lit floors far less: alone, the slide's sparks were three times ULTRAKILL's there (the owner, 2026-10-26: "the sparks
  // aren't the same"). us_bAddOverBack 0: the colour alone, as it was.)
  if (m.iBlend == B_ADD) AddedOver(af, afLight);
};

void AddedOver(FLOAT *af, const FLOAT *afLight) {
  const FLOAT fA = Clamp(af[3], 0.0f, 1.0f);
  // (ULTRAKILL's colour space is gamma, its added passes SrcAlpha One: the colour at its alpha straight on the picture)
  if (us_iUkLooks) {
    for (INDEX k = 0; k < 3; k++) af[k] = Clamp(af[k], 0.0f, 1.0f) * fA;
    af[3] = 1.0f;
    return;
  }
  for (INDEX k = 0; k < 3; k++) {
    const FLOAT fAdd = ToLinear(Clamp(af[k], 0.0f, 1.0f)) * fA;
    if (us_bAddOverBack) {
      const FLOAT fBack = Clamp(afLight[k] * 0.4f, 0.0f, 1.0f);
      af[k] = ToScreen(Clamp(ToLinear(fBack) + fAdd, 0.0f, 1.0f)) - fBack;
    } else {
      af[k] = ToScreen(fAdd);
    }
  }
  af[3] = 1.0f;
};

void TrailAdded(FLOAT *af) {
  const FLOAT fA = Clamp(af[3] * 2.0f, 0.0f, 1.0f);
  for (INDEX k = 0; k < 3; k++) af[k] = Clamp(af[k] * 0.5f, 0.0f, 1.0f) * fA;
  af[3] = 1.0f;
};

void RibbonTrail::Draw(CAnyProjection3D &aprC, const float *afProj, const float *afRange, const FLOAT3D &vAt, DOUBLE tmNow,
  FLOAT fLife, FLOAT fWidth, BOOL bSmooth, const FLOAT *afHead, const FLOAT *afTail, BOOL bBlended) {
  // (the time went back: a save loaded - none)
  if (ct > 0 && atm[(iNext + POINTS - 1) % POINTS] > tmNow + 0.001) Clear();
  const INDEX iLast = (iNext + POINTS - 1) % POINTS;
  if (ct == 0 || ((vAt - av[iLast]).Length() >= 0.1f * U && tmNow - atm[iLast] >= fLife / (POINTS - 4))) {
    av[iNext] = vAt;
    atm[iNext] = tmNow;
    iNext = (iNext + 1) % POINTS;
    ct = Min(ct + 1, (INDEX)POINTS);
  }
  // the points still alive, the oldest first, itself last
  FLOAT3D avW[POINTS + 1];
  INDEX n = 0;
  for (INDEX k = ct; k >= 1; k--) {
    const INDEX j = (iNext + POINTS - k) % POINTS;
    if (tmNow - atm[j] < fLife) avW[n++] = av[j];
  }
  if (n > 0 && (vAt - avW[n - 1]).Length() < 0.01f * U) n--;
  avW[n++] = vAt;
  if (n < 2) return;
  FLOAT afAlong[POINTS + 1];
  afAlong[n - 1] = 0.0f;
  for (INDEX k = n - 2; k >= 0; k--) afAlong[k] = afAlong[k + 1] + (avW[k + 1] - avW[k]).Length();
  if (afAlong[0] < 0.001f) return;
  FLOAT3D avV[POINTS + 1];
  for (INDEX k = 0; k < n; k++) aprC->PreClip(avW[k], avV[k]);
  float afPos[(POINTS + 1) * 6], afUV[(POINTS + 1) * 4];
  UBYTE aub[(POINTS + 1) * 8];
  unsigned int auIdx[POINTS * 6];
  memset(afUV, 0, sizeof(afUV));
  for (INDEX k = 0; k < n; k++) {
    const FLOAT f = afAlong[k] / afAlong[0];
    // (across the way it goes and the line of sight)
    FLOAT3D vSide = (avV[Min(k + 1, n - 1)] - avV[Max(k - 1, (INDEX)0)]) * avV[k];
    if (vSide.Length() < 1e-6f) vSide = FLOAT3D(1, 0, 0);
    vSide.SafeNormalize();
    vSide *= fWidth * 0.5f * U * (bSmooth ? 1.0f - f * f * (3.0f - 2.0f * f) : 1.0f - f);
    FLOAT afC[4];
    for (INDEX c = 0; c < 4; c++) afC[c] = afHead[c] + (afTail[c] - afHead[c]) * f;
    if (!bBlended) TrailAdded(afC);
    for (INDEX s = 0; s < 2; s++) {
      const FLOAT3D v = s == 0 ? avV[k] - vSide : avV[k] + vSide;
      const INDEX i = k * 2 + s;
      for (INDEX c = 0; c < 3; c++) {
        afPos[i * 3 + c] = v(c + 1);
        aub[i * 4 + c] = (UBYTE)Clamp(afC[c] * 255.0f + 0.5f, 0.0f, 255.0f);
      }
      aub[i * 4 + 3] = bBlended ? (UBYTE)Clamp(afC[3] * 255.0f + 0.5f, 0.0f, 255.0f) : 255;
    }
  }
  INDEX ctI = 0;
  for (INDEX k = 0; k + 1 < n; k++) {
    const unsigned int a = k * 2;
    auIdx[ctI++] = a; auIdx[ctI++] = a + 2; auIdx[ctI++] = a + 1;
    auIdx[ctI++] = a + 1; auIdx[ctI++] = a + 2; auIdx[ctI++] = a + 3;
  }
  vmdraw::DrawWorld(afProj, afRange, 0, afPos, afUV, aub, n * 2, auIdx, ctI, bBlended ? 2 : 1);
};

// a lit mesh added - the slam's ring (D-025). ULTRAKILL lights it by its vertices only (its shader, psx/vertexlit/
// transparent/zwrite, has no emission: the material's _EmissionColor is left from another) and adds it in linear light
// over what's behind it. Measured (2026-10-26), a band of the screen across the ring: in its Sandbox over a floor 0.40 it
// added 0.38 in linear light; ours over Ziggurrat's 0.57 added 0.59 at a light of 0.68 (its read 1.25 x 0.31, and 0.29 of
// that emission) - 0.44 for its 0.38: the floor's light x 0.35 (its walls stand sideways to what lit the floor). Sam's picture is the screen's: the colour
// that, times its texels, puts the floor where ULTRAKILL's adding would (the floor's brightness back from our read of its
// light: 0.4 of it). Ours added it plainly, at all its light - on a lit floor the ring was white (the owner, 2026-10-26).
static const FLOAT LIT_ADD_LIGHT = 0.35f;

static void LitAdded(FLOAT *af, const Material &m, const FLOAT *afLight, FLOAT fTexMean) {
  const FLOAT fTex = Max(fTexMean, 0.01f);
  const FLOAT *afMat = Colour(m);
  const FLOAT fAlpha = Clamp(af[3] * afMat[3], 0.0f, 1.0f);
  for (INDEX k = 0; k < 3; k++) {
    const FLOAT fLight = Min(afLight[k] * LIT_ADD_LIGHT, 1.0f);
    const FLOAT fBack = Clamp(afLight[k] * 0.4f, 0.0f, 1.0f);
    const FLOAT fAdd = fTex * afMat[k] * fLight * fAlpha;
    af[k] = Clamp((ToScreen(Clamp(ToLinear(fBack) + fAdd, 0.0f, 1.0f)) - fBack) / fTex, 0.0f, 1.0f);
  }
  af[3] = 1.0f;
};

// The slam's ring as ULTRAKILL's shader has it (psx/vertexlit/transparent/zwrite, its program read 2026-12-03): its
// texture's colour (0.88) times the light at its vertices times the material's _Color (1), blended by the texture's alpha -
// 0.49 all over - times its _OpacScale (the fade); the back faces left out, its depth written, queue 5000: after every
// other see-through thing. ULTRAKILL draws in the screen's colours, so does this. The light: Sam's where it is (D-025).
static void RingAsUK(FLOAT *af, const Material &m, const FLOAT *afLight) {
  const FLOAT *afMat = Colour(m);
  for (INDEX k = 0; k < 4; k++) af[k] *= afMat[k];
  for (INDEX k = 0; k < 3; k++) af[k] *= afLight[k];
};

// the stains near (us_fStainDist), the surface times their red (lit as it is). Was 60 m; the owner, 2026-10-26: "can the
// blood on the floor be drawn farther?" - 1000 m, the whole level: what it costs is bounded by the stains kept (4096),
// not by the distance - all of them around him on 07_Dunes, those ahead built (behind the eye skipped): 0.38 ms a
// frame, the frame 1.88 -> 2.14 ms; at 60 m 0.09.
FLOAT us_fStainDist = 1000.0f;

static void BuildStains(Pieces &pcs, CAnyProjection3D &aprC, const Cull &cull, BOOL bPred) {
  if (_astains.empty() || !_sd.bOk) return;
  Batch &b = pcs.Open(PK_STAINS, SH_WORLD, NULL, FALSE, bPred);
  const FLOAT3D vEye = aprC->pr_ViewerPlacement.pl_PositionVector;
  const FLOAT fTile = 1.0f / (FLOAT)_sd.ctTiles;
  const FLOAT afC[4] = { _sd.afColour[0], _sd.afColour[1], _sd.afColour[2], 1.0f };
  const FLOAT fFar2 = us_fStainDist * us_fStainDist;
  // (behind the eye: not built - about half of them, no need to clip what can't be seen; a stain's corner reaches its
  // size out of its middle)
  FLOAT3D vFwd;
  AnglesToDirectionVector(aprC->pr_ViewerPlacement.pl_OrientationAngle, vFwd);
  const FLOAT fBehind = -_sd.fSize * U * us_fStainSize * (1.0f + us_fStainStretch);
  for (size_t i = 0; i < _astains.size(); i++) {
    const Stain &st = _astains[i];
    const FLOAT3D vTo = st.vAt - vEye;
    if (!cull.bNone) {
      // (by the view predicted: what this one may have turned and moved since allowed for - Cull)
      FLOAT fB = fBehind;
      if (cull.fGrow > 0.0f || cull.fChord > 0.0f) fB -= cull.fGrow + vTo.Length() * cull.fChord;
      if (vTo % vFwd < fB || vTo % vTo > fFar2) continue;
    }
    FLOAT3D av[4];
    aprC->PreClip(st.vAt - st.vA - st.vB, av[0]);
    aprC->PreClip(st.vAt + st.vA - st.vB, av[1]);
    aprC->PreClip(st.vAt - st.vA + st.vB, av[2]);
    aprC->PreClip(st.vAt + st.vA + st.vB, av[3]);
    const unsigned int i0 = (unsigned int)b.afPos.size() / 3;
    const FLOAT u0 = st.iTile * fTile, u1 = u0 + fTile;
    b.Vertex(av[0], u0, 1, afC);
    b.Vertex(av[1], u1, 1, afC);
    b.Vertex(av[2], u0, 0, afC);
    b.Vertex(av[3], u1, 0, afC);
    const unsigned int aIdx[6] = { i0, i0 + 1, i0 + 2, i0 + 2, i0 + 1, i0 + 3 };
    for (INDEX k = 0; k < 6; k++) b.auIdx.push_back(aIdx[k]);
  }
  pcs.Close();
};

// a point of a sprite or mesh (its own space, u) through its transforms, the root's scale (grown), into Sam's world (m)
static FLOAT3D FlatToWorld(const Instance &in, const Flat &fl, const FlatRun &fr, FLOAT x, FLOAT y, FLOAT z) {
  FLOAT af[3] = { x, y, z };
  for (size_t i = 0; i < fl.axf.size(); i++) {
    const Xform &xf = fl.axf[i];
    const FLOAT fAdd = i == 0 ? fr.fScaleAdd : 0.0f;
    FLOAT afS[3] = { af[0] * (xf.afScale[0] + fAdd), af[1] * (xf.afScale[1] + fAdd), af[2] * (xf.afScale[2] + fAdd) }, afR[3];
    QRotate(xf.afRot, afS, afR);
    for (INDEX k = 0; k < 3; k++) af[k] = afR[k] + xf.afPos[k];
  }
  const Effect &e = *in.pe;
  af[0] *= e.afRootScale[0] + in.fGrow;
  af[1] *= e.afRootScale[1];
  af[2] *= e.afRootScale[2] + in.fGrow;
  return in.vAt + (in.vRight * af[0] + in.vUp * af[1] + in.vFwd * af[2]) * U;
};

static void BuildFlats(Pieces &pcs, const Instance &in, CAnyProjection3D &aprC, const FLOAT *afLight, BOOL bPred,
  ULONG &ctQuads) {
  const Effect &e = *in.pe;
  for (size_t k = 0; k < in.afr.size(); k++) {
    const FlatRun &fr = in.afr[k];
    const Flat &fl = e.aflat[k];
    if (fr.bDead || fl.mat.iBlend == B_INVISIBLE) continue;
    // (a PhysicalShockwave's sprite - the slam's filled disc: ULTRAKILL's leaves the floor under it all but as it was,
    // 0.035 lighter (its Sandbox, 2026-10-26); ours, a plain half-white disc, whitened the wave - left out)
    if (!fl.bMesh && e.fGrowSpeed > 0.0f) continue;
    // (its alpha is what fades: a sprite's whole, a mesh's times its colour's)
    Material m = fl.mat;
    if (!fl.bMesh) m.afColour[3] = 1.0f;
    FLOAT afC[4] = { 1, 1, 1, fr.fAlpha };
    const BOOL bRing = fl.bLit && m.iBlend == B_ADD && us_iUkLooks;
    if (bRing) RingAsUK(afC, m, afLight);
    else if (fl.bLit && m.iBlend == B_ADD) LitAdded(afC, m, afLight, fl.fTexMean);
    else Finish(afC, m, afLight);
    if (!fl.bMesh) {
      const FLOAT w = fl.fW * 0.5f, h = fl.fH * 0.5f;
      FLOAT3D av[4];
      aprC->PreClip(FlatToWorld(in, fl, fr, -w, -h, 0), av[0]);
      aprC->PreClip(FlatToWorld(in, fl, fr, w, -h, 0), av[1]);
      aprC->PreClip(FlatToWorld(in, fl, fr, -w, h, 0), av[2]);
      aprC->PreClip(FlatToWorld(in, fl, fr, w, h, 0), av[3]);
      Batch &b = pcs.Open(PK_MAT, SH_WORLD, &fl.mat, TRUE, bPred);
      const unsigned int i0 = (unsigned int)b.afPos.size() / 3;
      b.Vertex(av[0], 0, 1, afC);
      b.Vertex(av[1], 1, 1, afC);
      b.Vertex(av[2], 0, 0, afC);
      b.Vertex(av[3], 1, 0, afC);
      const unsigned int aIdx[6] = { i0, i0 + 1, i0 + 2, i0 + 2, i0 + 1, i0 + 3 };
      for (INDEX q = 0; q < 6; q++) b.auIdx.push_back(aIdx[q]);
      ctQuads++;
    } else {
      if (fl.auTri.empty()) continue;
      Batch &b = pcs.Open(PK_MAT, SH_WORLD, &fl.mat, FALSE, bPred);
      pcs.apc[pcs.ct - 1].bLast = bRing;
      const unsigned int i0 = (unsigned int)b.afPos.size() / 3;
      const BOOL bCamFade = fl.fCamFar > fl.fCamNear;
      for (size_t v = 0; v + 5 <= fl.afVert.size(); v += 5) {
        const FLOAT *pv = &fl.afVert[v];
        FLOAT3D vC;
        aprC->PreClip(FlatToWorld(in, fl, fr, pv[0], pv[1], pv[2]), vC);
        // (its uv's v up from the bottom; ours down from the top)
        if (bCamFade) {
          // (Unity's particle camera fade: its alpha by how far ahead of the eye it is - the explosion's sphere
          // gone right at the eye, whole 2 u on)
          FLOAT afV[4] = { afC[0], afC[1], afC[2], afC[3] };
          afV[3] *= Clamp((-vC(3) / U - fl.fCamNear) / (fl.fCamFar - fl.fCamNear), 0.0f, 1.0f);
          b.Vertex(vC, pv[3], 1.0f - pv[4], afV);
        } else {
          b.Vertex(vC, pv[3], 1.0f - pv[4], afC);
        }
      }
      for (size_t q = 0; q < fl.auTri.size(); q++) b.auIdx.push_back(i0 + fl.auTri[q]);
      ctQuads += (ULONG)(fl.auTri.size() / 3);
    }
    pcs.Close();
  }
};

// The quads and trails built (the night of 2026-10-22: in a horde's blood the trails were 3.2 of the effects' 4 ms
// built) - us_bFastBuild: each written in place, the batch grown once for them, the view's points through the
// projection's own matrix (its PreClip: rotated, moved - no call through its table a point), a colour turned to bytes
// once for both sides of a ribbon; 0: a push at a time, as before. us_bTestBuild: both ways each frame, compared (the
// fast one drawn).
INDEX us_bFastBuild = TRUE;
INDEX us_bTestBuild = FALSE;
static Batch _bSlow, _bFast;
static ULONG _ctCompared = 0, _ctDiffer = 0, _ctColourOff = 0;
static FLOAT _fPlaceOff = 0.0f;

static inline UBYTE ToByte(FLOAT f) { return (UBYTE)Clamp(f * 255.0f, 0.0f, 255.0f); };

static inline void View(CAnyProjection3D &aprC, const CProjection3D *ppr, BOOL bFast, const FLOAT3D &v, FLOAT3D &vOut) {
  if (bFast) vOut = v * ppr->pr_RotationMatrix + ppr->pr_TranslationVector;
  else aprC->PreClip(v, vOut);
};

// a system's particles as quads facing the view; their count
static ULONG Quads(Batch &b, CAnyProjection3D &aprC, const Cull &cull, const Instance &in, const System &s,
  const Running &run, const Material &m0, const FLOAT *afLightIn, BOOL bFast) {
  const CProjection3D *ppr = aprC;
  const size_t ct = run.ap.size();
  // (tinted by the floor's own colour: the place's light without its tint - half the floor's)
  const FLOAT fGrey = (afLightIn[0] + afLightIn[1] + afLightIn[2]) / 3.0f;
  const FLOAT afGrey[3] = { fGrey, fGrey, fGrey };
  const FLOAT *afLight = s.bTinted && in.bTint ? afGrey : afLightIn;
  unsigned int i0 = (unsigned int)(b.afPos.size() / 3);
  float *pfPos = NULL, *pfUV = NULL;
  UBYTE *pubCol = NULL;
  unsigned int *puIdx = NULL;
  const size_t iPos = b.afPos.size(), iUV = b.afUV.size(), iCol = b.aubCol.size(), iIdx = b.auIdx.size();
  size_t ctBuilt = 0;
  if (bFast && ct > 0) {
    b.afPos.resize(iPos + ct * 12);
    b.afUV.resize(iUV + ct * 8);
    b.aubCol.resize(iCol + ct * 16);
    b.auIdx.resize(iIdx + ct * 6);
    pfPos = &b.afPos[iPos];
    pfUV = &b.afUV[iUV];
    pubCol = &b.aubCol[iCol];
    puIdx = &b.auIdx[iIdx];
  }
  for (size_t ip = 0; ip < ct; ip++) {
    const Particle &p = run.ap[ip];
    const FLOAT fA = p.fAge / p.fLife;
    FLOAT fSize = p.fSize * (s.bSizeLife ? Eval(s.cSizeLife, fA, p.fRnd) : 1.0f) * U * 0.5f * in.fSizeMul;
    // (out of the view: not built - asked by the projection's own matrix, us_bTestBuild's two ways the same)
    const FLOAT3D vW = WorldOf(in, s, p);
    if (Culled(aprC, cull, vW * ppr->pr_RotationMatrix + ppr->pr_TranslationVector, fSize * 1.5f + 0.05f)) continue;
    ctBuilt++;
    FLOAT afC[4] = { p.afColour[0], p.afColour[1], p.afColour[2], p.afColour[3] };
    if (s.bColourLife) {
      FLOAT afL[4];
      Eval(s.colLife, fA, p.fRnd, afL);
      for (INDEX k = 0; k < 4; k++) afC[k] *= afL[k];
    }
    Finish(afC, m0, afLight);
    for (INDEX k = 0; k < 4; k++) afC[k] *= in.fBright;
    FLOAT3D vC;
    View(aprC, ppr, bFast, vW, vC);
    const FLOAT fRC = fSize * p.fRotC, fRS = fSize * p.fRotS;
    if (bFast) {
      static const FLOAT afX[4] = { -1, 1, -1, 1 }, afY[4] = { -1, -1, 1, 1 }, afU[4] = { 0, 1, 0, 1 }, afV[4] = { 1, 1, 0, 0 };
      const UBYTE aub[4] = { ToByte(afC[0]), ToByte(afC[1]), ToByte(afC[2]), ToByte(afC[3]) };
      for (INDEX v = 0; v < 4; v++) {
        pfPos[0] = vC(1) + (afX[v] * fRC - afY[v] * fRS);
        pfPos[1] = vC(2) + (afX[v] * fRS + afY[v] * fRC);
        pfPos[2] = vC(3);
        pfPos += 3;
        pfUV[0] = afU[v];
        pfUV[1] = afV[v];
        pfUV += 2;
        for (INDEX k = 0; k < 4; k++) pubCol[k] = aub[k];
        pubCol += 4;
      }
      puIdx[0] = i0; puIdx[1] = i0 + 1; puIdx[2] = i0 + 2; puIdx[3] = i0 + 2; puIdx[4] = i0 + 1; puIdx[5] = i0 + 3;
      puIdx += 6;
      i0 += 4;
    } else {
      const unsigned int iBase = (unsigned int)b.afPos.size() / 3;
      b.Vertex(vC + FLOAT3D(-fRC + fRS, -fRS - fRC, 0), 0, 1, afC);
      b.Vertex(vC + FLOAT3D(fRC + fRS, fRS - fRC, 0), 1, 1, afC);
      b.Vertex(vC + FLOAT3D(-fRC - fRS, -fRS + fRC, 0), 0, 0, afC);
      b.Vertex(vC + FLOAT3D(fRC - fRS, fRS + fRC, 0), 1, 0, afC);
      const unsigned int aIdx[6] = { iBase, iBase + 1, iBase + 2, iBase + 2, iBase + 1, iBase + 3 };
      for (INDEX k = 0; k < 6; k++) b.auIdx.push_back(aIdx[k]);
    }
  }
  if (bFast && ct > 0) {
    b.afPos.resize(iPos + ctBuilt * 12);
    b.afUV.resize(iUV + ctBuilt * 8);
    b.aubCol.resize(iCol + ctBuilt * 16);
    b.auIdx.resize(iIdx + ctBuilt * 6);
  }
  return (ULONG)ctBuilt;
};

// a system's particles' trails as ribbons facing the view; their quads' count
static ULONG Trails(Batch &b, CAnyProjection3D &aprC, const Cull &cull, const Instance &in, const System &s,
  const Running &run, const Material &m1, const FLOAT *afLight, BOOL bFast) {
  const CProjection3D *ppr = aprC;
  const BOOL bLocal = !s.bWorld && !s.bTrailWorld;
  ULONG ctQuads = 0;
  for (size_t ip = 0; ip < run.ap.size(); ip++) {
    const Particle &p = run.ap[ip];
    if (!p.bTrail || p.ctTrail < 1) continue;
    // (out of the view, all of it: not built - its sphere from the particle out past its farthest point; one in its
    // system's own space built as before)
    if (!bLocal) {
      const FLOAT3D vHeadW = WorldOf(in, s, p);
      FLOAT fFar = 0.0f;
      for (INDEX k = 0; k < p.ctTrail; k++) fFar = Max(fFar, (p.atp[k].v - vHeadW).MaxNorm());
      if (Culled(aprC, cull, vHeadW * ppr->pr_RotationMatrix + ppr->pr_TranslationVector, fFar * 1.7321f + 1.0f)) {
        continue;
      }
    }
    const FLOAT fA = p.fAge / p.fLife;
    FLOAT afLife[4];
    if (in.pgTrailLife != NULL) EvalGradient(*in.pgTrailLife, fA, afLife);
    else Eval(s.colTrailLife, fA, p.fRnd, afLife);
    // (the particle first, then its points newest to oldest - far, thinned: past us_fTrailFar every 2nd, past twice it
    // every 3rd, the oldest kept; a trail there a few pixels wide)
    FLOAT3D av[MAX_TRAIL + 1];
    INDEX ct = 0;
    const FLOAT3D vHead = WorldOf(in, s, p);
    View(aprC, ppr, bFast, vHead, av[ct++]);
    const FLOAT fDepth = -(vHead * ppr->pr_RotationMatrix + ppr->pr_TranslationVector)(3);
    const INDEX iStep = us_fTrailFar <= 0.0f || fDepth < us_fTrailFar ? 1 : fDepth < us_fTrailFar * 2.0f ? 2 : 3;
    for (INDEX k = p.ctTrail - 1; k >= 0; k--) {
      if (k != 0 && (p.ctTrail - 1 - k) % iStep != 0) continue;
      if (bLocal) {
        const FLOAT afL[3] = { p.atp[k].v(1), p.atp[k].v(2), p.atp[k].v(3) };
        View(aprC, ppr, bFast, ToWorld(in, s, afL), av[ct++]);
      } else {
        View(aprC, ppr, bFast, p.atp[k].v, av[ct++]);
      }
    }
    if (ct < 2) continue;
    const FLOAT fWidth = (s.bTrailSizeWidth ? p.fSize : 1.0f) * U * 0.5f * in.fSizeMul;
    const unsigned int i0 = (unsigned int)(b.afPos.size() / 3);
    float *pfPos = NULL, *pfUV = NULL;
    UBYTE *pubCol = NULL;
    unsigned int *puIdx = NULL;
    if (bFast) {
      const size_t iPos = b.afPos.size(), iUV = b.afUV.size(), iCol = b.aubCol.size(), iIdx = b.auIdx.size();
      b.afPos.resize(iPos + ct * 6);
      b.afUV.resize(iUV + ct * 4);
      b.aubCol.resize(iCol + ct * 8);
      b.auIdx.resize(iIdx + (ct - 1) * 6);
      pfPos = &b.afPos[iPos];
      pfUV = &b.afUV[iUV];
      pubCol = &b.aubCol[iCol];
      puIdx = &b.auIdx[iIdx];
    }
    for (INDEX k = 0; k < ct; k++) {
      const FLOAT t = (FLOAT)k / (FLOAT)(ct - 1);
      FLOAT afC[4];
      Eval(s.colTrail, t, p.fRnd, afC);
      for (INDEX c = 0; c < 4; c++) afC[c] *= afLife[c];
      if (s.bTrailInherit) for (INDEX c = 0; c < 4; c++) afC[c] *= p.afColour[c];
      Finish(afC, m1, afLight);
      const FLOAT3D vAlong = av[Min(k + 1, ct - 1)] - av[Max(k - 1, (INDEX)0)];
      FLOAT3D vSide = vAlong * av[k];
      if (vSide.Length() < 1e-6f) vSide = FLOAT3D(1, 0, 0);
      vSide.SafeNormalize();
      vSide *= fWidth * Eval(s.cTrailWidth, t, p.fRnd);
      if (bFast) {
        const FLOAT3D va = av[k] - vSide, vb = av[k] + vSide;
        pfPos[0] = va(1); pfPos[1] = va(2); pfPos[2] = va(3);
        pfPos[3] = vb(1); pfPos[4] = vb(2); pfPos[5] = vb(3);
        pfPos += 6;
        pfUV[0] = t; pfUV[1] = 0; pfUV[2] = t; pfUV[3] = 1;
        pfUV += 4;
        for (INDEX c = 0; c < 4; c++) pubCol[c] = pubCol[4 + c] = ToByte(afC[c]);
        pubCol += 8;
      } else {
        b.Vertex(av[k] - vSide, t, 0, afC);
        b.Vertex(av[k] + vSide, t, 1, afC);
      }
    }
    for (INDEX k = 0; k + 1 < ct; k++) {
      const unsigned int a = i0 + k * 2, b1 = a + 1, c = a + 2, d = a + 3;
      if (bFast) {
        puIdx[0] = a; puIdx[1] = c; puIdx[2] = b1; puIdx[3] = b1; puIdx[4] = c; puIdx[5] = d;
        puIdx += 6;
      } else {
        const unsigned int aIdx[6] = { a, c, b1, b1, c, d };
        for (INDEX q = 0; q < 6; q++) b.auIdx.push_back(aIdx[q]);
      }
    }
    ctQuads += ct - 1;
  }
  return ctQuads;
};

// (tests) two ways' batches the same: their places and UVs to a thousandth, their colours, their indices. Ribbons'
// (trails') places by each pair's middle and width: their side - across the view of where they go - turns on the two
// ways' rounding where one is seen end on (a dot there): 1 to 5.6 mm off at random, by its width (2026-10-27)
static void Compare(const Batch &a, const Batch &b, BOOL bRibbons) {
  _ctCompared++;
  BOOL bDiffer = a.afPos.size() != b.afPos.size() || a.afUV.size() != b.afUV.size() || a.aubCol.size() != b.aubCol.size() ||
    a.auIdx.size() != b.auIdx.size() || (bRibbons && a.afPos.size() % 6 != 0);
  if (!bDiffer && bRibbons) {
    for (size_t i = 0; i < a.afPos.size(); i += 6) {
      const FLOAT3D vA0(a.afPos[i], a.afPos[i + 1], a.afPos[i + 2]), vA1(a.afPos[i + 3], a.afPos[i + 4], a.afPos[i + 5]);
      const FLOAT3D vB0(b.afPos[i], b.afPos[i + 1], b.afPos[i + 2]), vB1(b.afPos[i + 3], b.afPos[i + 4], b.afPos[i + 5]);
      const FLOAT3D vMid = (vA0 + vA1 - vB0 - vB1) * 0.5f;
      for (INDEX k = 1; k <= 3; k++) _fPlaceOff = Max(_fPlaceOff, Abs(vMid(k)));
      _fPlaceOff = Max(_fPlaceOff, Abs((vA1 - vA0).Length() - (vB1 - vB0).Length()));
    }
  } else if (!bDiffer) {
    for (size_t i = 0; i < a.afPos.size(); i++) _fPlaceOff = Max(_fPlaceOff, Abs(a.afPos[i] - b.afPos[i]));
  }
  if (!bDiffer) {
    for (size_t i = 0; i < a.afUV.size(); i++) _fPlaceOff = Max(_fPlaceOff, Abs(a.afUV[i] - b.afUV[i]));
    for (size_t i = 0; i < a.aubCol.size(); i++) if (a.aubCol[i] != b.aubCol[i]) _ctColourOff++;
    for (size_t i = 0; i < a.auIdx.size(); i++) bDiffer |= a.auIdx[i] != b.auIdx[i];
  }
  if (bDiffer) _ctDiffer++;
};

// one batch after another's (its indices moved on by the other's vertices)
static void Append(Batch &to, const Batch &from) {
  const unsigned int iBase = (unsigned int)(to.afPos.size() / 3);
  to.afPos.insert(to.afPos.end(), from.afPos.begin(), from.afPos.end());
  to.afUV.insert(to.afUV.end(), from.afUV.begin(), from.afUV.end());
  to.aubCol.insert(to.aubCol.end(), from.aubCol.begin(), from.aubCol.end());
  for (size_t i = 0; i < from.auIdx.size(); i++) to.auIdx.push_back(iBase + from.auIdx[i]);
};

// The frame's effects built into pieces, as they were drawn (each flush now a piece): the stains, then each running
// one's sprites and meshes, its systems' particles and trails. iWhich: 0 - all; 1 - all but those placed by the view
// (the helper thread's build); 2 - those alone (built here, by the view itself). bPred: built by the view predicted.
struct BuildCount { ULONG ctQuads; double dTrails; };

static void Build(Pieces &pcs, CAnyProjection3D &aprC, const Cull &cull, INDEX iWhich, BOOL bPred, BuildCount &bc) {
  if (iWhich != 2) BuildStains(pcs, aprC, cull, bPred);
  for (size_t iIn = 0; iIn < _ai.size(); iIn++) {
    const Instance &in = _ai[iIn];
    if ((iWhich == 1 && in.bView) || (iWhich == 2 && !in.bView)) continue;
    const FLOAT *afLight = in.afL;
    BuildFlats(pcs, in, aprC, afLight, bPred, bc.ctQuads);
    for (size_t is = 0; is < in.pe->asys.size(); is++) {
      const System &s = in.pe->asys[is];
      const Running &run = in.arun[is];
      if (run.ap.empty()) continue;
      // the particles themselves (a quad facing the view each)
      const Material &m0 = s.amat[0];
      if (m0.iBlend != B_INVISIBLE) {
        Batch &b = pcs.Open(PK_MAT, SH_QUADS, &m0, FALSE, bPred);
        if (us_bTestBuild) {
          _bSlow.Clear();
          _bFast.Clear();
          Quads(_bSlow, aprC, cull, in, s, run, m0, afLight, FALSE);
          bc.ctQuads += Quads(_bFast, aprC, cull, in, s, run, m0, afLight, TRUE);
          Compare(_bSlow, _bFast, FALSE);
          Append(b, _bFast);
        } else {
          bc.ctQuads += Quads(b, aprC, cull, in, s, run, m0, afLight, us_bFastBuild);
        }
        pcs.Close();
      }
      // their trails (a ribbon from the particle back through where it went)
      const Material &m1 = s.amat[1];
      if (s.bTrail && m1.iBlend != B_INVISIBLE) {
        const double dTrails = perf::Now();
        Batch &b = pcs.Open(PK_MAT, SH_RIBBONS, &m1, FALSE, bPred);
        if (us_bTestBuild) {
          _bSlow.Clear();
          _bFast.Clear();
          Trails(_bSlow, aprC, cull, in, s, run, m1, afLight, FALSE);
          bc.ctQuads += Trails(_bFast, aprC, cull, in, s, run, m1, afLight, TRUE);
          Compare(_bSlow, _bFast, TRUE);
          Append(b, _bFast);
        } else {
          bc.ctQuads += Trails(b, aprC, cull, in, s, run, m1, afLight, us_bFastBuild);
        }
        pcs.Close();
        bc.dTrails += perf::Now() - dTrails;
      }
    }
  }
};

// The pieces drawn in their order - the slam's rings apart (bLast: those alone; TRUE back - there are some); those built by
// the view predicted through the delta to this one's (afDelta)
static BOOL DrawPieces(const Pieces &pcs, const float *afProj, const float *afRange, const float *afDelta, BOOL bLast) {
  BOOL bDeltaOn = FALSE, bAnyLast = FALSE;
  for (size_t i = 0; i < pcs.ct; i++) {
    const Piece &pc = pcs.apc[i];
    const Batch &b = pcs.ab[i];
    if (b.auIdx.empty()) continue;
    if (pc.bLast) bAnyLast = TRUE;
    if (!pc.bLast != !bLast) continue;
    const BOOL bDelta = pc.bPred && afDelta != NULL;
    if (bDelta != bDeltaOn) {
      vmdraw::WorldModelview(bDelta ? afDelta : NULL);
      bDeltaOn = bDelta;
    }
    if (pc.iKind == PK_STAINS) {
      vmdraw::SetCutoff(0.5f);
      vmdraw::DrawWorld(afProj, afRange, TexGL(_sd.strTexture), &b.afPos[0], &b.afUV[0], &b.aubCol[0],
        (int)b.afPos.size() / 3, &b.auIdx[0], (int)b.auIdx.size(), 6);
    } else if (pc.bAlpha1) {
      Material m = *pc.pm;
      m.afColour[3] = 1.0f;
      FlushBatch(b, afProj, afRange, m);
    } else {
      FlushBatch(b, afProj, afRange, *pc.pm, pc.bLast);
    }
  }
  if (bDeltaOn) vmdraw::WorldModelview(NULL);
  return bAnyLast;
};

// the view's rings, its other pieces drawn: how they're drawn (DrawLast, this view's still)
static struct Late { BOOL bAny, bUseJob; float afProj[16], afRange[2], afDelta[16]; } _late;

void DrawLast(void) {
  if (!_late.bAny) return;
  _late.bAny = FALSE;
  vmdraw::Begin();
  if (_late.bUseJob) DrawPieces(_pcsJob, _late.afProj, _late.afRange, _late.afDelta, TRUE);
  DrawPieces(_pcsHere, _late.afProj, _late.afRange, NULL, TRUE);
  vmdraw::End();
};

// Each running one's light for its build (D-025; one with lights of its own shines by itself: 1 1 1). Here, Sam's
// world drawn: CachedLight's - its last read's answer taken, a new read asked when stale and the frame's reads allow.
static void LightsAsk(CDrawPort *pdp, CAnyProjection3D &aprC) {
  for (size_t i = 0; i < _ai.size(); i++) {
    Instance &in = _ai[i];
    in.afL[0] = in.afL[1] = in.afL[2] = 1.0f;
    if (in.pe->alights.empty()) CachedLight(pdp, aprC, in.vAt, in.lc, in.afL);
  }
};

// ...and before he draws it, for the helper thread's build: what's known - its last answer; where it's seen with none
// yet, the last read's (CachedLight's own choice; nothing asked - there's no picture to read yet)
static void LightsKnown(CAnyProjection3D &aprC, PIX pixW, PIX pixH) {
  for (size_t i = 0; i < _ai.size(); i++) {
    Instance &in = _ai[i];
    in.afL[0] = in.afL[1] = in.afL[2] = 1.0f;
    if (!in.pe->alights.empty()) continue;
    const FLOAT *af = in.lc.bHas ? in.lc.af : OnScreenWH(aprC, in.vAt, pixW, pixH) ? _afLightLast : NULL;
    if (af != NULL) for (INDEX k = 0; k < 3; k++) in.afL[k] = af[k];
  }
};

// The frame's time and its simulation (no more often than us_fParticleHz: at 500 frames a second thousands of drops were
// worked out 500 times). FALSE: nothing to draw.
static FLOAT _fSimAcc = 0.0f;

// (the blood drops' trails: Material.bCut - no build of the helper's on as it's changed, Step's callers have joined it)
static void ApplyLooks(void) {
  static INDEX iOn = -1;
  if (iOn == us_iUkLooks) return;
  iOn = us_iUkLooks;
  for (std::map<std::string, Effect>::iterator it = _mapEffects.begin(); it != _mapEffects.end(); ++it) {
    for (size_t s = 0; s < it->second.asys.size(); s++) {
      for (INDEX k = 0; k < 2; k++) {
        Material &m = it->second.asys[s].amat[k];
        if (m.bCut) m.iBlend = us_iUkLooks ? B_TEST : B_PREMUL;
      }
    }
  }
};

static BOOL Step(CWorld &wo) {
  ApplyLooks();
  const DOUBLE tmNow = gametime::Drawn();
  // (the time went back - a save loaded: none)
  if (_tmLast >= 0.0 && tmNow < _tmLast - 0.001) { _ai.clear(); _astains.clear(); }
  const FLOAT dt = _tmLast < 0.0 || tmNow < _tmLast ? 0.0f : Min((FLOAT)(tmNow - _tmLast), 0.1f);
  _tmLast = tmNow;
  if (_ai.empty() && _astains.empty()) return FALSE;
  _fSimAcc += dt;
  if (us_fParticleHz <= 0.0f || _fSimAcc >= 1.0f / us_fParticleHz) {
    perf::Scope sSim(perf::EFX_SIM);
    Simulate(wo, _fSimAcc);
    _fSimAcc = 0.0f;
  }
  return !(_ai.empty() && _astains.empty());
};

// ---- the helper thread's build (docs/PERF.md item 4; the owner, 2026-11-27: "save the processors")
// In a horde's blood the effects' build was 2.7 of the frame's 10 ms, all on Sam's one thread - and nothing of it reads
// his world: our particles' places, our trails, our stains, by a projection. So it's asked of the helper thread before he
// draws his world (Kick, OnPreDraw: the frame's simulation first, its rays in his world here) and taken after (the
// view's start - OnRenderView): built meanwhile, beside him. Nothing of ours touches what it reads till then - every
// call that changes the effects joins it first (Join), and in that span this thread runs only Sam's drawing of his world.
// The view isn't known before he draws it: the build goes by the frame before's (the view predicted), and is drawn
// through the delta from that one to this one's (a matrix to GL: the points exactly where they are, the quads facing a
// view a frame old - a few degrees at most); what this view may see beyond the old one's, built too (Cull's margins).
// Turned or moved past those - built here again, as before, this frame. Those the view places each frame (the napalm's
// drops at the muzzle: FollowsView) built here by the view itself.
INDEX us_bEffectsThread = TRUE;
INDEX us_iTestThread = 0;
static BOOL _bKicked = FALSE;       // the helper's build asked this frame
static BOOL _bViewDone = FALSE;     // this frame's first view drawn (its projection the next frame's prediction)
static CAnyProjection3D _aprPred;   // the view predicted: the frame before's first one (prepared as ours draw by)
static BOOL _bPred = FALSE;
static PIX _pixPredW = 0, _pixPredH = 0;
static FLOAT _fTurnLast = 0.0f, _fMoveLast = 0.0f;       // (deg, m) the view's turn and move from the frame before
static FLOAT _fTurnMargin = 0.0f, _fMoveMargin = 0.0f;   // what the job's cull allowed for
static Cull _cullJob = { 0.0f, 0.0f, FALSE };
static DOUBLE _tmKick = 0.0;
static unsigned int _uX87Kick = 0, _uMxcsrKick = 0;
static double _dJob = 0.0;
static ULONG _ctJobQuads = 0;
static ULONG _ctKicks = 0, _ctJobsDrawn = 0, _ctRebuilt = 0, _ctTimeMoved = 0, _ctViewBuilt = 0;
static FLOAT _fRebuiltTurn = 0.0f, _fRebuiltMove = 0.0f;
static ULONG _ctTested = 0, _ctTestDiffer = 0, _ctTestPoints = 0;
static FLOAT _fTestOff = 0.0f;

static void BuildJob(void *) {
  const double d0 = perf::Now();
  BuildCount bc = { 0, 0.0 };
  _pcsJob.Clear();
  Build(_pcsJob, _aprPred, _cullJob, 1, TRUE, bc);
  _ctJobQuads = bc.ctQuads;
  _dJob = perf::Now() - d0;
};

void Join(void) {
  if (!helper::Busy()) return;
  perf::Add(perf::EFX_WAIT, helper::Join());
};

void Kick(CWorld *pwo) {
  Join();
  _bKicked = FALSE;
  _bViewDone = FALSE;
  if (!us_bEffectsThread || !us_bParticles || !_bPred || pwo == NULL || us_iLightReads <= 0 || !Async() ||
    !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL) return;
  const double d0 = perf::Now();
  if (Step(*pwo)) {
    LightsKnown(_aprPred, _pixPredW, _pixPredH);
    // (what this frame's view may have turned and moved since the one predicted: half as much again as the frame
    // before's, a degree and 5 cm more)
    _fTurnMargin = Min(_fTurnLast * 1.5f + 1.0f, 20.0f);
    _fMoveMargin = Min(_fMoveLast * 1.5f + 0.05f, 5.0f);
    _cullJob.fChord = 2.0f * sinf(_fTurnMargin * 0.5f * (PI / 180.0f));
    _cullJob.fGrow = _fMoveMargin * (1.0f + _cullJob.fChord);
    _cullJob.bNone = us_iTestThread == 2;
    _tmKick = gametime::Drawn();
    __control87_2(0, 0, &_uX87Kick, NULL);
    _uMxcsrKick = _mm_getcsr();
    helper::Start(&BuildJob, NULL);
    _bKicked = TRUE;
    _ctKicks++;
  }
  const double d = perf::Now() - d0;
  perf::Add(perf::RV_PARTICLES, d);
  perf::AddSub(perf::SUB_PARTICLES, d);
  perf::InWorldSpan(d);
};

// The view's projection as ours draw by: no object's placement; the depth as the world's (Sam draws it in the buffer's
// first 0.9 with a sky or without - measured 2026-10-19 in Sand Canyon and the Tomb of Ramses, no sky: 0.823 for a floor
// 2.19 m off - the Tomb's coins and stains were behind it all)
static void Prepared(CAnyProjection3D &apr, CAnyProjection3D &aprC) {
  aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
};

// From the view predicted (the space the helper built in) to this one's: GL's column-major 4x4 (a point of the view is
// its rotation times the world's plus its translation - Sam's v * m is m times v); the turn (deg) and move (m) between
static void Delta(const CProjection3D &prFrom, const CProjection3D &prTo, float *af, FLOAT &fTurn, FLOAT &fMove) {
  const FLOATmatrix3D &mF = prFrom.pr_RotationMatrix, &mT = prTo.pr_RotationMatrix;
  FLOAT aaf[3][3];
  for (INDEX r = 0; r < 3; r++) {
    for (INDEX c = 0; c < 3; c++) {
      aaf[r][c] = mT(r + 1, 1) * mF(c + 1, 1) + mT(r + 1, 2) * mF(c + 1, 2) + mT(r + 1, 3) * mF(c + 1, 3);
      af[c * 4 + r] = aaf[r][c];
    }
  }
  const FLOAT3D &vF = prFrom.pr_TranslationVector, &vT = prTo.pr_TranslationVector;
  for (INDEX r = 0; r < 3; r++) af[12 + r] = vT(r + 1) - (aaf[r][0] * vF(1) + aaf[r][1] * vF(2) + aaf[r][2] * vF(3));
  af[3] = af[7] = af[11] = 0.0f;
  af[15] = 1.0f;
  const FLOAT fCos = Clamp((aaf[0][0] + aaf[1][1] + aaf[2][2] - 1.0f) * 0.5f, -1.0f, 1.0f);
  fTurn = acosf(fCos) * (180.0f / PI);
  fMove = (prTo.pr_ViewerPlacement.pl_PositionVector - prFrom.pr_ViewerPlacement.pl_PositionVector).Length();
};

// (tests) the helper's build checked, us_iTestThread: 1 - against the same built here (the view predicted, its cull, its
// lights, its floating point settings): the same to the bit, or it read something that moved under it; 2 - against this
// view's own, none culled: its points through the delta where this view's are - the stains', sprites' and meshes'
// points, the quads' middles, the ribbons' pairs' middles - within a millimetre (and the float's own at their distance)
static void TestJob(CAnyProjection3D &aprC, const float *afDelta) {
  BuildCount bc = { 0, 0.0 };
  _pcsTest.Clear();
  if (us_iTestThread == 1) {
    unsigned int uX87 = 0, uWas = 0;
    __control87_2(0, 0, &uX87, NULL);
    const unsigned int uMxcsr = _mm_getcsr();
    __control87_2(_uX87Kick, _MCW_PC | _MCW_RC | _MCW_EM | _MCW_IC, &uWas, NULL);
    _mm_setcsr(_uMxcsrKick);
    Build(_pcsTest, _aprPred, _cullJob, 1, TRUE, bc);
    __control87_2(uX87, _MCW_PC | _MCW_RC | _MCW_EM | _MCW_IC, &uWas, NULL);
    _mm_setcsr(uMxcsr);
  } else {
    Cull cull = CULL_EXACT;
    cull.bNone = TRUE;
    Build(_pcsTest, aprC, cull, 1, FALSE, bc);
  }
  _ctTested++;
  BOOL bDiffer = _pcsTest.ct != _pcsJob.ct;
  for (size_t i = 0; !bDiffer && i < _pcsJob.ct; i++) {
    const Piece &pa = _pcsJob.apc[i], &pb = _pcsTest.apc[i];
    const Batch &ba = _pcsJob.ab[i], &bb = _pcsTest.ab[i];
    if (pa.iKind != pb.iKind || pa.iShape != pb.iShape || pa.pm != pb.pm || pa.bAlpha1 != pb.bAlpha1 || pa.bLast != pb.bLast ||
      ba.afPos.size() != bb.afPos.size() || ba.afUV.size() != bb.afUV.size() || ba.aubCol.size() != bb.aubCol.size() ||
      ba.auIdx.size() != bb.auIdx.size()) {
      bDiffer = TRUE;
      break;
    }
    if (us_iTestThread == 1) {
      if (memcmp(&ba.afPos[0], &bb.afPos[0], ba.afPos.size() * sizeof(float)) != 0 ||
        memcmp(&ba.afUV[0], &bb.afUV[0], ba.afUV.size() * sizeof(float)) != 0 ||
        memcmp(&ba.aubCol[0], &bb.aubCol[0], ba.aubCol.size()) != 0 ||
        memcmp(&ba.auIdx[0], &bb.auIdx[0], ba.auIdx.size() * sizeof(unsigned int)) != 0) bDiffer = TRUE;
      _ctTestPoints += (ULONG)(ba.afPos.size() / 3);
      continue;
    }
    const size_t ctGroup = pa.iShape == SH_QUADS ? 4 : pa.iShape == SH_RIBBONS ? 2 : 1;
    const size_t ctV = ba.afPos.size() / 3;
    for (size_t v = 0; v + ctGroup <= ctV; v += ctGroup) {
      FLOAT3D vA(0, 0, 0), vB(0, 0, 0);
      for (size_t g = 0; g < ctGroup; g++) {
        const size_t k = (v + g) * 3;
        vA += FLOAT3D(ba.afPos[k], ba.afPos[k + 1], ba.afPos[k + 2]);
        vB += FLOAT3D(bb.afPos[k], bb.afPos[k + 1], bb.afPos[k + 2]);
      }
      vA /= (FLOAT)ctGroup;
      vB /= (FLOAT)ctGroup;
      const FLOAT3D vAt(afDelta[0] * vA(1) + afDelta[4] * vA(2) + afDelta[8] * vA(3) + afDelta[12],
        afDelta[1] * vA(1) + afDelta[5] * vA(2) + afDelta[9] * vA(3) + afDelta[13],
        afDelta[2] * vA(1) + afDelta[6] * vA(2) + afDelta[10] * vA(3) + afDelta[14]);
      const FLOAT fOff = (vAt - vB).Length();
      _fTestOff = Max(_fTestOff, fOff);
      _ctTestPoints++;
      if (fOff > 0.001f + 2e-6f * vB.Length()) bDiffer = TRUE;
    }
  }
  if (bDiffer) _ctTestDiffer++;
};

// A view's effects: built (all here, or those the view places alone - the rest the helper's), drawn
static void DrawView(CWorld &wo, CAnyProjection3D &aprC, CDrawPort *pdp, BOOL bView, BOOL bJob, BOOL bUseJob,
  const float *afDelta) {
  if (!bJob && !Step(wo)) return;
  if ((_ai.empty() && _astains.empty() && !bUseJob) || !bView || !vmdraw::Ready() || _pGfx == NULL ||
    _pGfx->GetCurrentAPI() != GAT_OGL) return;
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  // (tests: the helper's build against one here - before the lights below change what it was built by)
  if (bUseJob && us_iTestThread != 0) TestJob(aprC, afDelta);
  // each one's light: its last read's answer taken, a new read asked (Sam's world is drawn now)
  LightsAsk(pdp, aprC);
  BuildCount bc = { 0, 0.0 };
  _pcsHere.Clear();
  {
    perf::Scope sBuild(perf::EFX_BUILD);
    Build(_pcsHere, aprC, CULL_EXACT, bUseJob ? 2 : 0, FALSE, bc);
  }
  perf::Add(perf::EFX_TRAILS, bc.dTrails);
  _ctDrawnQuads += bc.ctQuads + (bUseJob ? _ctJobQuads : 0);
  if (bUseJob && _pcsHere.ct > 0) _ctViewBuilt++;
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  {
    perf::Scope sGL(perf::EFX_GL);
    BOOL bRings = bUseJob && DrawPieces(_pcsJob, afProj, afRange, afDelta, FALSE);
    if (DrawPieces(_pcsHere, afProj, afRange, NULL, FALSE)) bRings = TRUE;
    if (bRings) {
      _late.bAny = TRUE;
      _late.bUseJob = bUseJob;
      memcpy(_late.afProj, afProj, sizeof(afProj));
      memcpy(_late.afRange, afRange, sizeof(afRange));
      if (bUseJob) memcpy(_late.afDelta, afDelta, sizeof(_late.afDelta));
    }
  }
  vmdraw::End();
};

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  Join();
  _late.bAny = FALSE;
  const BOOL bFirst = !_bViewDone;
  _bViewDone = TRUE;
  const BOOL bJob = _bKicked && bFirst;
  _bKicked = FALSE;
  if (bJob) {
    perf::Add(perf::EFX_HELPER, _dJob);
    if (gametime::Drawn() != _tmKick) _ctTimeMoved++;
  }
  const BOOL bView = apr.IsPerspective() && pdp != NULL;
  CAnyProjection3D aprC;
  if (bView) Prepared(apr, aprC);
  // (the view's turn and move since the one predicted: the job's delta - and whether its cull allowed for them; the
  // next frame's margins)
  float afDelta[16];
  BOOL bUseJob = FALSE;
  if (bFirst && bView && _bPred) {
    FLOAT fTurn = 0.0f, fMove = 0.0f;
    Delta(*(CProjection3D *)_aprPred, *(CProjection3D *)aprC, afDelta, fTurn, fMove);
    const FLOAT fFovWas = ((CPerspectiveProjection3D *)(CProjection3D *)_aprPred)->ppr_FOVWidth;
    const FLOAT fFov = ((CPerspectiveProjection3D *)(CProjection3D *)aprC)->ppr_FOVWidth;
    const BOOL bSameScreen = Abs(fFov - fFovWas) < 0.001f && pdp->GetWidth() == _pixPredW && pdp->GetHeight() == _pixPredH;
    const BOOL bWithin = fTurn <= _fTurnMargin && fMove <= _fMoveMargin;
    if (bJob) {
      // (tests, us_iTestThread 2: none culled - the delta checked however far it turned)
      bUseJob = bSameScreen && (bWithin || us_iTestThread == 2);
      if (bUseJob) {
        _ctJobsDrawn++;
      } else {
        _ctRebuilt++;
        _fRebuiltTurn = fTurn;
        _fRebuiltMove = fMove;
      }
    }
    _fTurnLast = fTurn;
    _fMoveLast = fMove;
  }
  DrawView(wo, aprC, pdp, bView, bJob, bUseJob, afDelta);
  // (this view the next frame's prediction)
  if (bFirst && bView) {
    _aprPred = aprC;
    _pixPredW = pdp->GetWidth();
    _pixPredH = pdp->GetHeight();
    _bPred = TRUE;
  }
};

static CTString ThreadStatus(void) {
  return CTString(0, "the helper thread's build %s: asked %u frames, drawn %u (built here again %u - the view turned "
    "%.1f deg / moved %.2f m past its margin, the last), placed by the view built here %u frames; the time drawn moved "
    "%u; checked %u frames (%s): %u differ, %u points, off %.5f m at most; %s",
    us_bEffectsThread ? "on" : "off", _ctKicks, _ctJobsDrawn, _ctRebuilt, _fRebuiltTurn, _fRebuiltMove, _ctViewBuilt,
    _ctTimeMoved, _ctTested, us_iTestThread == 1 ? "the same built here" : us_iTestThread == 2 ? "through the delta" : "-",
    _ctTestDiffer, _ctTestPoints, _fTestOff, helper::Status().str_String);
};

void Reset(void) {
  Join();
  _ai.clear();
  _astains.clear();
  _mapFloors.clear();
  _tmLast = -1.0f;
};

void Preload(void) {
  Join();
  // (every effect and its pictures read now, as the level loads - the first explosion or spark of a kind read them in
  // the middle of a fight: 10-36 ms frames on the owner's game)
  const CTString strDir = _fnmApplicationPath + "Mods\\UltraSam\\Particles\\";
  WIN32_FIND_DATAA fd;
  HANDLE h = FindFirstFileA((strDir + "*.txt").str_String, &fd);
  INDEX ctFx = 0, ctTex = 0;
  if (h != INVALID_HANDLE_VALUE) {
    do {
      std::string str = fd.cFileName;
      if (str.size() > 4) str.resize(str.size() - 4);
      if (str != "BloodStain") { Load(str.c_str()); ctFx++; }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
  }
  ReadStain();
  h = FindFirstFileA((strDir + "*.tga").str_String, &fd);
  if (h != INVALID_HANDLE_VALUE) {
    do {
      std::string str = fd.cFileName;
      if (str.size() > 4) str.resize(str.size() - 4);
      Tex &tx = _mapTex[str];
      if (!tx.bTried) {
        tx.bTried = TRUE;
        tx.bOk = tga::Read(strDir + str.c_str() + ".tga", tx.w, tx.h, tx.aub);
        tx.uGL = 0;
        tx.ulGeneration = 0;
        ctTex++;
      }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
  }
  US_LOG(SB_TAG " particles: %d effects, %d pictures read ahead\n", ctFx, ctTex);
  // (the driver's start for a texture's read back, taken here: in the first slide on grass it was 0.3 s)
  const DOUBLE dStart = realtime::Now();
  if (vmdraw::WarmTextureReads()) {
    US_LOG(SB_TAG " particles: the first read of a texture back %.2f ms\n", (FLOAT)((realtime::Now() - dStart) * 1000.0));
  }
};

CTString Status(void) {
  Join();
  INDEX ctLive = 0, ctLoaded = 0, ctMissing = 0;
  for (size_t i = 0; i < _ai.size(); i++) for (size_t k = 0; k < _ai[i].arun.size(); k++) ctLive += (INDEX)_ai[i].arun[k].ap.size();
  for (std::map<std::string, Effect>::const_iterator it = _mapEffects.begin(); it != _mapEffects.end(); ++it) {
    if (it->second.bOk) ctLoaded++; else ctMissing++;
  }
  return CTString(0, "particles %s: %d effects read (%d missing), %d running, %d particles live; %u spawned, %u emitted, "
    "%u quads drawn; drop rays %u (%.0f a second); screen reads saved %u (reads %d a frame, every %d); stains %d (%u made, "
    "%s); last spawned %s; tinted last by %s; built %s (the ways compared %u times: %u differ, places off %.5f, colours off "
    "%u); trails %s; %s",
    us_bParticles ? "on" : "off", ctLoaded, ctMissing,
    (INDEX)_ai.size(), ctLive, _ctSpawned, _ctParticles, _ctDrawnQuads, _ctRays, us_fParticleRayHz, _ctReadsSaved,
    us_iLightReads, us_iLightEvery, (INDEX)_astains.size(), _ctStains,
    !_sd.bTried ? "not read yet" : _sd.bOk ? "read" : "MISSING", _strLast.c_str(), _strTint.str_String,
    us_bFastBuild ? "in place" : "a push at a time",
    _ctCompared, _ctDiffer, _fPlaceOff, _ctColourOff, us_bUkTrails ? "as ULTRAKILL's shader" : "by the material, as before",
    ThreadStatus().str_String);
};

}; // namespace
