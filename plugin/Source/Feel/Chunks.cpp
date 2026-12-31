/* UltraSam - ULTRAKILL's environment gibs. See Chunks.h. */
#include "StdH.h"
#include "RealTime.h"
#include "Chunks.h"
#include "Particles.h"
#include "VmDraw.h"
#include "Usmd.h"
#include "Sweep.h"
#include "SamGame.h"
#include "GameTime.h"
#include <vector>
#include <stdlib.h>

namespace chunks {

INDEX us_bEnviroGibs = TRUE;

static const FLOAT U = 1.9f / 2.9f;        // m in a unit (D-013)
static const FLOAT GRAVITY = 40.0f;        // u/s^2
static const FLOAT LIFE = 5.0f;            // s: its RemoveOnTime
static const FLOAT SPEED = 30.0f;          // u/s: its impulse 30 on a mass of 1
static const FLOAT FRICTION = 0.6f;        // Unity's default physic material's (none set on them)
static const FLOAT RADIUS = 0.15f;         // u: its sweep against the world (its box, about)
static const FLOAT TRAIL = 0.1f;           // s: its TrailRenderer's time
static const INDEX MAX_GIBS = 64;
// a broken cannonball's (its breakEffect BreakParticleBig's BreakChunks: StoneChunk1..4 twice over - their own Wall
// material, floortiles2c; each thrown Random.Range(-45, 45) u/s every way from where it broke, turned any way; a
// Rigidbody each as the gibs' - mass 1, falling, no bounce; gone in 5 s; their trail 0.5 s, grey from whole to nothing)
static const FLOAT BREAK_SPEED = 45.0f;    // u/s each way at most
static const FLOAT BREAK_TRAIL = 0.5f;     // s
static const INDEX BREAK_MODELS = 4;
static const INDEX MODELS = 6 + BREAK_MODELS;

struct Gib {
  FLOAT3D vPos, vPrev, vVel;
  FLOATmatrix3D mRot;
  FLOAT tmBorn;
  INDEX iModel;              // 0..2 stone, 3..5 wood; 6..9 a broken cannonball's
  CTextureData *ptd;         // the floor's texture (NULL: its own stand-in)
  BOOL bResting;
  ULONG ulBurst;             // its burst - its pile's light
  FLOAT fRadius;             // u: its sweep against the world
  FLOAT fTrail;              // s: its trail's time
  UBYTE ubTrailAlpha;        // its trail's alpha at its head
  particles::LightCache lc;
};
static std::vector<Gib> _agb;
// a burst's bits lie close together: one light read for them all, in their middle (a screen read stalls the frame - the
// most of their cost)
struct Pile { ULONG ulBurst; particles::LightCache lc; FLOAT afLight[3]; };
static std::vector<Pile> _apl;
INDEX us_bGibLightEach = FALSE;   // (tests: each its own light, as at first - to measure the two)
static ULONG _ctBursts = 0, _ctGibs = 0, _ctNoSurface = 0, _ctBare = 0, _ctBreaks = 0;
static INDEX _iLastSurface = -1;
// (what drawing them costs: seconds over the frames it ran with some out)
static DOUBLE _dDrawSec = 0.0;
static ULONG _ctDrawFrames = 0;
static usmd::Model _amd[MODELS];
static const char *const _astrModel[MODELS] = { "ChunkStone1.usmd", "ChunkStone2.usmd", "ChunkStone3.usmd",
  "ChunkWood1.usmd", "ChunkWood2.usmd", "ChunkWood3.usmd",
  "ChunkBreak1.usmd", "ChunkBreak2.usmd", "ChunkBreak3.usmd", "ChunkBreak4.usmd" };
// (a broken cannonball's bits: their sweep's radius - half their thinnest side, as they'd lie on their flattest one,
// worked out from the model as it's read; the gibs' own 0.15 till then)
static FLOAT _afBreakRadius[BREAK_MODELS] = { 0.15f, 0.15f, 0.15f, 0.15f };

static void LoadModels(void) {
  for (INDEX k = 0; k < MODELS; k++) {
    if (_amd[k].bTried) continue;
    usmd::Load(_amd[k], _astrModel[k], k < 6 ? "environment gib" : "broken cannonball's bit");
    if (k < 6 || !_amd[k].bOk || _amd[k].afPos.size() < 3) continue;
    FLOAT afLo[3] = { 1e9f, 1e9f, 1e9f }, afHi[3] = { -1e9f, -1e9f, -1e9f };
    for (size_t v = 0; v + 2 < _amd[k].afPos.size(); v += 3) {
      for (INDEX c = 0; c < 3; c++) {
        afLo[c] = Min(afLo[c], _amd[k].afPos[v + c]);
        afHi[c] = Max(afHi[c], _amd[k].afPos[v + c]);
      }
    }
    const FLOAT fThin = Min(afHi[0] - afLo[0], Min(afHi[1] - afLo[1], afHi[2] - afLo[2]));
    _afBreakRadius[k - 6] = Clamp(fThin * 0.5f, 0.15f, 0.6f);
  }
};

static FLOAT Rnd(FLOAT f0, FLOAT f1) { return f0 + (f1 - f0) * (rand() / (FLOAT)RAND_MAX); };

// its FootstepSet's gibs by Sam's surface (its Player Footstep Set: Generic - stone; Wood, WoodThin - planks; Sand,
// Grass, Carpet, Glass, Hologram - none; any other - Generic's): sand and grass none, wood planks, water none, the rest
// stone
static INDEX KindOf(const CBrushPolygon *pbpo) {
  switch (pbpo->bpo_bppProperties.bpp_ubSurfaceType) {
    case game::SURFACE_WOOD: return 1;
    case game::SURFACE_SAND: case game::SURFACE_RED_SAND: case game::SURFACE_GRASS: case game::SURFACE_GRASS_SLIDING:
    case game::SURFACE_GRASS_NOIMPACT: case game::SURFACE_WATER: return -1;
  }
  return 0;
};

void Burst(CEntity *pen, const FLOAT3D &vAt, const FLOAT3D &vDir, INDEX ctGibs) {
  if (!us_bEnviroGibs || pen == NULL || ctGibs <= 0) return;
  // (TryGetSurfaceData: the world along the way within 5 u)
  FLOAT3D vD = vDir;
  vD.SafeNormalize();
  CCastRay cr(sweep::CastFrom(vAt), vAt, vAt + vD * (5.0f * U));
  cr.cr_ttHitModels = CCastRay::TT_NONE;
  cr.cr_bHitTranslucentPortals = FALSE;
  pen->GetWorld()->CastRay(cr);
  CBrushPolygon *pbpo = cr.cr_pbpoBrushPolygon;
  if (cr.cr_penHit == NULL || pbpo == NULL) {
    _ctNoSurface++;
    return;
  }
  const INDEX iKind = KindOf(pbpo);
  _iLastSurface = pbpo->bpo_bppProperties.bpp_ubSurfaceType;
  if (iKind < 0) {
    _ctBare++;
    return;
  }
  FLOAT3D vN = FLOAT3D(pbpo->bpo_pbplPlane->bpl_plAbsolute);
  vN.SafeNormalize();
  if (vN % vD > 0.0f) vN = -vN;
  CTextureData *ptd = (CTextureData *)pbpo->bpo_abptTextures[0].bpt_toTexture.GetData();
  _ctBursts++;
  Pile pl;
  pl.ulBurst = _ctBursts;
  pl.afLight[0] = pl.afLight[1] = pl.afLight[2] = 1.0f;
  _apl.push_back(pl);
  for (INDEX i = 0; i < ctGibs; i++) {
    if ((INDEX)_agb.size() >= MAX_GIBS) _agb.erase(_agb.begin());
    Gib g;
    // (a unit off the surface, turned any way; thrown off it, its spread 1.5 each way - from the fourth on 1.5 / (i / 2))
    g.vPos = g.vPrev = cr.cr_vHit + vN * U;
    MakeRotationMatrixFast(g.mRot, ANGLE3D(Rnd(0.0f, 360.0f), Rnd(-90.0f, 90.0f), Rnd(0.0f, 360.0f)));
    FLOAT fSpread = 1.5f;
    if (i >= 3) fSpread /= (FLOAT)(i / 2);
    FLOAT3D v = vN + FLOAT3D(Rnd(-fSpread, fSpread), Rnd(-fSpread, fSpread), Rnd(-fSpread, fSpread));
    v.SafeNormalize();
    g.vVel = v * (SPEED * U);
    g.tmBorn = _pTimer->CurrentTick();
    g.iModel = iKind * 3 + (rand() % 3);
    g.ptd = ptd;
    g.bResting = FALSE;
    g.ulBurst = _ctBursts;
    g.fRadius = RADIUS;
    g.fTrail = TRAIL;
    g.ubTrailAlpha = 125;   // (0.49)
    _agb.push_back(g);
    _ctGibs++;
  }
};

void Break(CEntity *pen, const FLOAT3D &vAt) {
  if (pen == NULL) return;
  LoadModels();
  _ctBursts++;
  _ctBreaks++;
  Pile pl;
  pl.ulBurst = _ctBursts;
  pl.afLight[0] = pl.afLight[1] = pl.afLight[2] = 1.0f;
  _apl.push_back(pl);
  // (its chunks in their order, StoneChunk1..4 and again; each its own random velocity - Random.Range's whole numbers,
  // -45 to 44 - from nothing: VelocityChange on a body just made)
  for (INDEX i = 0; i < 2 * BREAK_MODELS; i++) {
    if ((INDEX)_agb.size() >= MAX_GIBS) _agb.erase(_agb.begin());
    Gib g;
    g.vPos = g.vPrev = vAt;
    MakeRotationMatrixFast(g.mRot, ANGLE3D(Rnd(0.0f, 360.0f), Rnd(-90.0f, 90.0f), Rnd(0.0f, 360.0f)));
    FLOAT3D v;
    for (INDEX c = 1; c <= 3; c++) v(c) = (FLOAT)((rand() % (2 * (INDEX)BREAK_SPEED)) - (INDEX)BREAK_SPEED);
    g.vVel = v * U;
    g.tmBorn = _pTimer->CurrentTick();
    g.iModel = 6 + (i % BREAK_MODELS);
    g.ptd = NULL;   // (their own material - getEnviroMaterial off)
    g.bResting = FALSE;
    g.ulBurst = _ctBursts;
    g.fRadius = _afBreakRadius[i % BREAK_MODELS];
    g.fTrail = BREAK_TRAIL;
    g.ubTrailAlpha = 255;
    _agb.push_back(g);
    _ctGibs++;
  }
};

void OnStep(CEntity *pen) {
  // (piles with none of their bits left: gone)
  for (size_t p = 0; p < _apl.size();) {
    BOOL bAny = FALSE;
    for (size_t i = 0; i < _agb.size() && !bAny; i++) bAny = _agb[i].ulBurst == _apl[p].ulBurst;
    if (bAny) p++;
    else _apl.erase(_apl.begin() + p);
  }
  if (_agb.empty() || pen == NULL) return;
  const FLOAT dt = _pTimer->TickQuantum;
  const FLOAT tmNow = _pTimer->CurrentTick();
  for (size_t i = 0; i < _agb.size();) {
    Gib &g = _agb[i];
    if (tmNow - g.tmBorn > LIFE || tmNow < g.tmBorn - 0.01f) {
      _agb.erase(_agb.begin() + i);
      continue;
    }
    g.vPrev = g.vPos;
    if (g.bResting) {
      i++;
      continue;
    }
    // (falling; the world met - no bounce: its way along it, the floor's friction slowing it to a stop)
    g.vVel(2) -= GRAVITY * U * dt;
    const FLOAT3D vTo = g.vPos + g.vVel * dt;
    const sweep::Hit h = sweep::Sphere(pen, g.vPos, vTo, g.fRadius * U);
    if (h.pen != NULL && h.bWorld && h.pbpo != NULL) {
      FLOAT3D vN = FLOAT3D(h.pbpo->bpo_pbplPlane->bpl_plAbsolute);
      vN.SafeNormalize();
      if (vN % g.vVel > 0.0f) vN = -vN;
      FLOAT3D vDir = vTo - g.vPos;
      vDir.SafeNormalize();
      g.vPos = g.vPos + vDir * h.fDist + vN * (0.01f * U);
      g.vVel -= vN * (g.vVel % vN);
      if (vN(2) > 0.5f) {
        const FLOAT fV = g.vVel.Length(), fSlow = FRICTION * GRAVITY * U * dt;
        if (fV <= fSlow) {
          g.vVel = FLOAT3D(0, 0, 0);
          g.bResting = TRUE;
        } else {
          g.vVel *= (fV - fSlow) / fV;
        }
      }
    } else {
      g.vPos = vTo;
    }
    i++;
  }
};

unsigned int SamTexture(CTextureData *ptd) {
  if (ptd == NULL) return 0;
  ULONG ul = ptd->td_ulObject;
  if (ptd->td_ctFrames > 1) ul = ptd->td_pulObjects != NULL ? ptd->td_pulObjects[0] : 0;
  return ul > 0 && ul < 1000000 ? (unsigned int)ul : 0;
};

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (_agb.empty() || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL ||
    !apr.IsPerspective()) return;
  LoadModels();
  const DOUBLE dStart = realtime::Now();
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  const FLOAT fLerp = Clamp(_pTimer->GetLerpFactor(), 0.0f, 1.0f);
  const DOUBLE tmNow = gametime::Drawn();
  // (their light first - the picture read before the pass: a pile's once, in its bits' middle; each its own for tests)
  std::vector<FLOAT> afLight(_agb.size() * 3, 1.0f);
  if (us_bGibLightEach) {
    for (size_t i = 0; i < _agb.size(); i++) {
      particles::CachedLight(pdp, aprC, Lerp(_agb[i].vPrev, _agb[i].vPos, fLerp), _agb[i].lc, &afLight[i * 3]);
    }
  } else {
    for (size_t p = 0; p < _apl.size(); p++) {
      Pile &pl = _apl[p];
      FLOAT3D vMid(0, 0, 0);
      INDEX ct = 0;
      for (size_t i = 0; i < _agb.size(); i++) {
        if (_agb[i].ulBurst != pl.ulBurst) continue;
        vMid += Lerp(_agb[i].vPrev, _agb[i].vPos, fLerp);
        ct++;
      }
      if (ct == 0) continue;
      particles::CachedLight(pdp, aprC, vMid / (FLOAT)ct, pl.lc, pl.afLight);
      for (size_t i = 0; i < _agb.size(); i++) {
        if (_agb[i].ulBurst == pl.ulBurst) for (INDEX c = 0; c < 3; c++) afLight[i * 3 + c] = pl.afLight[c];
      }
    }
  }
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  std::vector<float> afT, afTUV;
  std::vector<UBYTE> aubT;
  std::vector<unsigned int> auT;
  for (size_t i = 0; i < _agb.size(); i++) {
    const Gib &g = _agb[i];
    usmd::Model &md = _amd[g.iModel];
    if (!md.bOk) continue;
    const FLOAT3D vAt = Lerp(g.vPrev, g.vPos, fLerp);
    FLOAT3D vC;
    aprC->PreClip(vAt, vC);
    if (vC(3) > 1.0f * U) continue;
    const INDEX ctV = (INDEX)md.afPos.size() / 3;
    std::vector<float> afV(ctV * 3);
    std::vector<UBYTE> aubC(ctV * 4, 255);
    UBYTE aubL[3];
    for (INDEX c = 0; c < 3; c++) aubL[c] = (UBYTE)Clamp(afLight[i * 3 + c] * 255.0f, 0.0f, 255.0f);
    for (INDEX v = 0; v < ctV; v++) {
      const FLOAT3D vLocal(md.afPos[v * 3], md.afPos[v * 3 + 1], md.afPos[v * 3 + 2]);
      FLOAT3D vView;
      aprC->PreClip(vAt + (vLocal * U) * g.mRot, vView);
      afV[v * 3] = vView(1); afV[v * 3 + 1] = vView(2); afV[v * 3 + 2] = vView(3);
      for (INDEX c = 0; c < 3; c++) aubC[v * 4 + c] = aubL[c];
    }
    unsigned int uTex = SamTexture(g.ptd);
    if (uTex == 0) uTex = usmd::Texture(md);
    vmdraw::DrawWorld(afProj, afRange, uTex, &afV[0], &md.afUV[0], &aubC[0], ctV, &md.auIdx[0], (int)md.auIdx.size(), 0);
    // (its trail: back along its way over its last 0.1 s, grey 0.45 at 0.49 to nothing, its size wide to none - a broken
    // cannonball's bits' over 0.5 s, from whole)
    if (g.bResting || tmNow - g.tmBorn < 0.02) continue;
    const FLOAT fBack = Min(g.fTrail, (FLOAT)(tmNow - g.tmBorn));
    FLOAT3D v0, v1;
    aprC->PreClip(vAt, v0);
    aprC->PreClip(vAt - g.vVel * fBack, v1);
    FLOAT3D vSide = (v1 - v0) * v0;
    if (vSide.Length() < 1e-6f || v0(3) > -0.05f || v1(3) > -0.05f) continue;
    vSide.SafeNormalize();
    vSide *= 0.2f * U;
    const unsigned int n = (unsigned int)(afT.size() / 3);
    const FLOAT3D av[4] = { v0 - vSide, v0 + vSide, v1, v1 };
    for (INDEX k = 0; k < 4; k++) {
      afT.push_back(av[k](1)); afT.push_back(av[k](2)); afT.push_back(av[k](3));
      afTUV.push_back(0.0f); afTUV.push_back(0.0f);
      aubT.push_back(115); aubT.push_back(115); aubT.push_back(115); aubT.push_back(k < 2 ? g.ubTrailAlpha : 0);
    }
    auT.push_back(n); auT.push_back(n + 2); auT.push_back(n + 1);
    auT.push_back(n + 1); auT.push_back(n + 2); auT.push_back(n + 3);
  }
  if (!auT.empty()) vmdraw::DrawWorld(afProj, afRange, 0, &afT[0], &afTUV[0], &aubT[0], (int)afT.size() / 3, &auT[0], (int)auT.size(), 2);
  vmdraw::End();
  _dDrawSec += realtime::Now() - dStart;
  _ctDrawFrames++;
};

// (its models read ahead - a world's load, Main's US_OnWorldLoad: their first use read them then, a hitch)
void Preload(void) {
  LoadModels();
};

void Reset(void) {
  _agb.clear();
  _apl.clear();
};

CTString Status(void) {
  INDEX ctResting = 0;
  for (size_t i = 0; i < _agb.size(); i++) ctResting += _agb[i].bResting ? 1 : 0;
  INDEX ctBreakModels = 0;
  for (INDEX k = 6; k < MODELS; k++) ctBreakModels += _amd[k].bOk ? 1 : 0;
  return CTString(0, "environment gibs %s: %u bursts, %u gibs, %d out now (%d resting), %u with no surface, %u on a "
    "surface with none (last surface %d); %u broken cannonballs' (%d of %d models); drawn %.3f ms a frame over %u frames",
    us_bEnviroGibs ? "on" : "off", _ctBursts, _ctGibs, (INDEX)_agb.size(), ctResting, _ctNoSurface, _ctBare, _iLastSurface,
    _ctBreaks, ctBreakModels, BREAK_MODELS, _ctDrawFrames > 0 ? _dDrawSec * 1000.0 / _ctDrawFrames : 0.0, _ctDrawFrames);
};

}; // namespace
