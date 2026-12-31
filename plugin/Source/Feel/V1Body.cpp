/* UltraSam - V1 whole in Sam's body's place. See V1Body.h. */
#include "StdH.h"
#include "V1Body.h"
#include "Perf.h"
#include "SBridge.h"
#include "Player.h"
#include "Movement.h"
#include "UsMove.h"
#include "LevelStats.h"
#include "VmDraw.h"
#include "Particles.h"
#include "Tga.h"
#include "GameTime.h"
#include <math.h>
#include <stdio.h>
#include <string>
#include <vector>

namespace v1body {

INDEX us_bV1Body = TRUE;
FLOAT us_fV1Height = 2.2f;
FLOAT us_fV1RunSpeed = 7.0f;
INDEX us_iV1Debug = 0;
INDEX us_iV1Clip = -1;
FLOAT us_fV1Time = -1.0f;
FLOAT us_fV1Turn = 0.0f;
FLOAT us_fV1Pitch = 0.0f;

// his clips (the converter's names)
enum { CL_IDLE = 0, CL_RUN, CL_JUMP, CL_FALL, CL_LAND, CL_DASH, CL_SLIDE, CL_SPIN, CL_SLAMSTART, CL_SLAMEND, CL_DANCE,
  CL_DOWN, CL_COUNT };
static const char *const CLIP_NAMES[CL_COUNT] = { "Idle", "Running", "Jump", "Falling", "Landing", "Dash", "Sliding",
  "Spin", "SlamStart", "SlamEnd", "VictoryDance", "KnockedDown" };
static const FLOAT FADE = 0.15f;      // s: a clip into the next
static const FLOAT AIR_GRACE = 0.15f; // s off the ground before he's in the air (a step down isn't a jump)
static const FLOAT DOWN_HOLD = 0.55f; // s: V2's KnockedDown lies flat here - he gets up after it (1.1 s on); dead, held

// --- the file (tools/convert_v1body.py)
struct Clip { std::string strName; INDEX iFirst, ctFrames; FLOAT fLength; BOOL bLoop; };
struct Part {
  INDEX iTex, iGlow, ctVerts;
  std::vector<float> afPos, afNrm, afUV, afW;   // Sam's axes, ULTRAKILL's units; 4 weights a vertex
  std::vector<UBYTE> aubBone;                  // 4 bones a vertex
  std::vector<unsigned int> auIdx;
};
struct Tex { std::string strFile; INDEX w, h; std::vector<UBYTE> aubRGBA; unsigned int uGL; ULONG ulGeneration; };

static BOOL _bTried = FALSE, _bOk = FALSE;
static CTString _strProblem = "not read yet";
static FLOAT _fFPS = 30.0f, _fRestHeight = 1.0f, _fFeet = 0.0f;
static INDEX _ctFrames = 0, _ctBones = 0, _ctVertsAll = 0;
static std::vector<Clip> _aClips;
static INDEX _aiClip[CL_COUNT];
static std::vector<Part> _aParts;
static std::vector<Tex> _aTex;
static std::vector<float> _afSkin;   // [frame][bone] 3x4, row-major

template<class T> static BOOL Get(FILE *f, T &v) { return fread(&v, sizeof(T), 1, f) == 1; };

static BOOL Load(void) {
  _bTried = TRUE;
  const double dFrom = perf::Now();
  for (INDEX i = 0; i < CL_COUNT; i++) _aiClip[i] = -1;
  const CTString strDir = _fnmApplicationPath + "Mods\\UltraSam\\Models\\";
  FILE *f = fopen((strDir + "V1Body.usvb").str_String, "rb");
  if (f == NULL) {
    _strProblem = "no Mods\\UltraSam\\Models\\V1Body.usvb (tools/convert_v1body.py, tools/deploy.ps1)";
    CPrintF(SB_TAG " v1 body: %s - Sam's body hidden, nothing in its place\n", _strProblem.str_String);
    return FALSE;
  }
  char achMagic[4];
  INDEX iVersion = 0, ctClips = 0, ctParts = 0, ctTex = 0;
  BOOL bOk = fread(achMagic, 1, 4, f) == 4 && memcmp(achMagic, "USVB", 4) == 0 && Get(f, iVersion) && iVersion == 1
    && Get(f, _fFPS) && Get(f, _ctFrames) && Get(f, ctClips) && Get(f, ctParts) && Get(f, ctTex) && Get(f, _ctBones)
    && Get(f, _fRestHeight) && Get(f, _fFeet) && _fFPS > 0.0f && _ctFrames > 0 && ctClips > 0 && ctClips < 64
    && ctParts > 0 && ctParts < 16 && ctTex >= 0 && ctTex < 16 && _ctBones > 0 && _ctBones <= 256 && _fRestHeight > 0.01f;
  for (INDEX i = 0; bOk && i < ctTex; i++) {
    char achName[64];
    bOk = fread(achName, 1, 64, f) == 64;
    achName[63] = 0;
    Tex t;
    t.strFile = achName;
    t.uGL = 0;
    t.ulGeneration = 0;
    if (bOk && !tga::Read(strDir + achName, t.w, t.h, t.aubRGBA)) {
      _strProblem.PrintF("its texture %s unreadable", achName);
      bOk = FALSE;
    }
    _aTex.push_back(t);
  }
  for (INDEX i = 0; bOk && i < ctClips; i++) {
    char achName[32];
    Clip c;
    INDEX iLoop = 0;
    bOk = fread(achName, 1, 32, f) == 32 && Get(f, c.iFirst) && Get(f, c.ctFrames) && Get(f, c.fLength) && Get(f, iLoop)
      && c.iFirst >= 0 && c.ctFrames > 0 && c.iFirst + c.ctFrames <= _ctFrames;
    achName[31] = 0;
    c.strName = achName;
    c.bLoop = iLoop != 0;
    _aClips.push_back(c);
    for (INDEX k = 0; k < CL_COUNT; k++) {
      if (c.strName == CLIP_NAMES[k]) _aiClip[k] = i;
    }
  }
  for (INDEX i = 0; bOk && i < ctParts; i++) {
    Part p;
    INDEX ctIdx = 0;
    bOk = Get(f, p.iTex) && Get(f, p.iGlow) && Get(f, p.ctVerts) && Get(f, ctIdx) && p.ctVerts > 0 && p.ctVerts < 100000
      && ctIdx > 0 && ctIdx < 600000 && p.iTex < ctTex && p.iGlow < ctTex;
    if (!bOk) break;
    p.afPos.resize(p.ctVerts * 3);
    p.afNrm.resize(p.ctVerts * 3);
    p.afUV.resize(p.ctVerts * 2);
    p.afW.resize(p.ctVerts * 4);
    p.aubBone.resize(p.ctVerts * 4);
    for (INDEX v = 0; bOk && v < p.ctVerts; v++) {
      float af[8];
      bOk = fread(af, sizeof(float), 8, f) == 8 && fread(&p.aubBone[v * 4], 1, 4, f) == 4
        && fread(&p.afW[v * 4], sizeof(float), 4, f) == 4;
      memcpy(&p.afPos[v * 3], &af[0], 12);
      memcpy(&p.afNrm[v * 3], &af[3], 12);
      memcpy(&p.afUV[v * 2], &af[6], 8);
      for (INDEX k = 0; k < 4; k++) {
        if (p.aubBone[v * 4 + k] >= _ctBones) { p.aubBone[v * 4 + k] = 0; p.afW[v * 4 + k] = 0.0f; }
      }
    }
    p.auIdx.resize(ctIdx);
    bOk = bOk && fread(&p.auIdx[0], sizeof(unsigned int), ctIdx, f) == (size_t)ctIdx;
    for (INDEX k = 0; bOk && k < ctIdx; k++) bOk = p.auIdx[k] < (unsigned int)p.ctVerts;
    _ctVertsAll += p.ctVerts;
    _aParts.push_back(p);
  }
  if (bOk) {
    _afSkin.resize(_ctFrames * _ctBones * 12);
    bOk = fread(&_afSkin[0], sizeof(float), _afSkin.size(), f) == _afSkin.size();
  }
  fclose(f);
  if (bOk && (_aiClip[CL_IDLE] < 0 || _aiClip[CL_RUN] < 0)) {
    _strProblem = "no Idle or Running clip in it";
    bOk = FALSE;
  }
  if (!bOk) {
    if (_strProblem == "not read yet") _strProblem = "V1Body.usvb unreadable (an old file? tools/convert_v1body.py)";
    CPrintF(SB_TAG " v1 body: %s - Sam's body hidden, nothing in its place\n", _strProblem.str_String);
    _aParts.clear();
    _afSkin.clear();
    return FALSE;
  }
  _strProblem = "";
  US_LOG(SB_TAG " v1 body: V1Body.usvb read - %d vertices in %d parts, %d bones, %d clips, %d frames (%.1f ms)\n",
    _ctVertsAll, (INDEX)_aParts.size(), _ctBones, (INDEX)_aClips.size(), _ctFrames, (perf::Now() - dFrom) * 1000.0);
  return TRUE;
};

void Preload(void) {
  if (us_bV1Body && !_bTried) _bOk = Load();
};

// --- what he does (each tick) - his clip
static INDEX _iClip = CL_IDLE, _iPrevClip = -1;
static FLOAT _tClip = 0.0f, _tPrev = 0.0f;   // s into his clip, into the last (fading out)
static FLOAT _fFade = 1.0f;                  // the last into this one: 0..1
static FLOAT _fRate = 1.0f;                  // his clip's pace (the run's by his speed)
static FLOAT _tAir = 0.0f;                   // s off the ground
static BOOL _bSlammed = FALSE;               // in a slam: its end at the landing
static INDEX _iLand = CL_LAND;
static FLOAT _tLandLeft = 0.0f;
static FLOAT3D _vLast(0, 0, 0);
static BOOL _bLast = FALSE;
static FLOAT _fHSpeed = 0.0f, _fVSpeed = 0.0f;
static FLOAT _fYaw = 0.0f;
static BOOL _bYaw = FALSE;
static CEntity *_penHidden = NULL;           // Sam's body hidden for the frame being drawn
static BOOL _bSamShown = FALSE;              // ...and Sam would have drawn it (his model shown, not hidden by him)
static ULONG _ctHidden = 0, _ctLeftHidden = 0, _ctDrawn = 0, _ctNotOurs = 0;
static CTString _strLastViewer = "none";

static FLOAT ClipLength(INDEX iClip) {
  const INDEX i = _aiClip[iClip];
  return i >= 0 ? _aClips[i].fLength : 0.0f;
};

static void Want(INDEX iClip) {
  if (iClip == _iClip) return;
  if (_bOk && _aiClip[iClip] < 0) iClip = CL_IDLE;
  if (iClip == _iClip) return;
  _iPrevClip = _iClip;
  _tPrev = _tClip;
  _fFade = 0.0f;
  _iClip = iClip;
  _tClip = 0.0f;
};

static FLOAT WrapAngle(FLOAT a) {
  while (a > 180.0f) a -= 360.0f;
  while (a < -180.0f) a += 360.0f;
  return a;
};

void OnStep(CEntity *pen) {
  // (Sam's body never left hidden past the frame it was hidden for - a draw that didn't end)
  if (_penHidden != NULL) {
    _penHidden->en_ulFlags &= ~ENF_HIDDEN;
    _penHidden = NULL;
    _ctLeftHidden++;
  }
  if (pen == NULL || !us_bV1Body) {
    _bLast = FALSE;
    return;
  }
  const FLOAT dt = _pTimer->TickQuantum;
  const CPlacement3D pl = pen->GetPlacement();
  CMovableEntity *pme = (pen->GetPhysicsFlags() & EPF_MOVABLE) ? (CMovableEntity *)pen : NULL;
  FLOAT3D vUp(0.0f, 1.0f, 0.0f);
  if (pme != NULL && pme->en_vGravityDir.Length() > 0.5f) vUp = -pme->en_vGravityDir;
  FLOAT3D vVel(0.0f, 0.0f, 0.0f);
  if (_bLast) vVel = (pl.pl_PositionVector - _vLast) / dt;
  _vLast = pl.pl_PositionVector;
  _bLast = TRUE;
  // (a teleport, a load: no speed of it)
  if (vVel.Length() > 80.0f) vVel = FLOAT3D(0.0f, 0.0f, 0.0f);
  _fVSpeed = vVel % vUp;
  const FLOAT3D vFlat = vVel - vUp * _fVSpeed;
  _fHSpeed = vFlat.Length();
  // his facing: where he runs (as Clash's V1 turns to it), else where he looks
  FLOAT fTarget = pl.pl_OrientationAngle(1);
  if (_fHSpeed > 1.0f && Abs(vUp(2)) > 0.9f) fTarget = atan2f(-vFlat(1), -vFlat(3)) * (180.0f / PI);
  if (!_bYaw) {
    _fYaw = fTarget;
    _bYaw = TRUE;
  }
  _fYaw = WrapAngle(_fYaw + Clamp(WrapAngle(fTarget - _fYaw), -720.0f * dt, 720.0f * dt));
  // his clip
  const BOOL bOurs = movement::Tracked() == pen;
  const BOOL bGround = bOurs ? usmove::Ground() : (pme != NULL && pme->en_penReference != NULL);
  const BOOL bAlive = (pen->GetFlags() & ENF_ALIVE) && ((CLiveEntity *)pen)->en_fHealth > 0.0f;
  INDEX iWant = CL_IDLE;
  if (!bAlive) {
    iWant = CL_DOWN;
  } else if (bOurs && usmove::Slamming()) {
    iWant = CL_SLAMSTART;
    _bSlammed = TRUE;
    _tAir += dt;
  } else if (bOurs && usmove::Sliding()) {
    iWant = CL_SLIDE;
  } else if (bOurs && usmove::Dashing()) {
    iWant = CL_DASH;
  } else if (!bGround && (_tAir += dt) > AIR_GRACE) {
    iWant = _fVSpeed > 0.5f ? CL_JUMP : CL_FALL;
    // (a jump's own rise played out before the fall)
    if (_iClip == CL_JUMP && _fVSpeed > -2.0f && _tClip < 0.5f) iWant = CL_JUMP;
  } else if (bGround) {
    if (_bSlammed || _tAir > 0.3f) {
      _iLand = _bSlammed ? CL_SLAMEND : CL_LAND;
      _tLandLeft = ClipLength(_iLand);
    }
    _bSlammed = FALSE;
    _tAir = 0.0f;
    if (_tLandLeft > 0.0f && _fHSpeed < 3.0f) {
      _tLandLeft -= dt;
      iWant = _iLand;
    } else {
      _tLandLeft = 0.0f;
      // (the game's ending, standing: Clash's victory dance - the owner's "the dance is funny")
      iWant = _fHSpeed > 1.0f ? CL_RUN : levelstats::GameEnding() ? CL_DANCE : CL_IDLE;
    }
  } else {
    // (just off the ground: as he was)
    iWant = _iClip;
  }
  Want(iWant);
  _fRate = _iClip == CL_RUN ? Clamp(_fHSpeed / Max(us_fV1RunSpeed, 0.1f), 0.4f, 2.5f) : 1.0f;
};

// --- the frame
static DOUBLE _tmLastFrame = -1.0;   // (as drawn - gametime::Drawn)
static ULONG _ulAdvancedFrame = 0;

static void Advance(void) {
  if (_ulAdvancedFrame == perf::Frame()) return;
  _ulAdvancedFrame = perf::Frame();
  const DOUBLE tmNow = gametime::Drawn();
  FLOAT dt = _tmLastFrame < 0.0 ? 0.0f : (FLOAT)(tmNow - _tmLastFrame);
  _tmLastFrame = tmNow;
  dt = Clamp(dt, 0.0f, 0.1f);
  _tClip += dt * _fRate;
  _tPrev += dt;
  _fFade = Min(_fFade + dt / FADE, 1.0f);
};

// a clip's time in its frames: a loop's wrapped (its last frame its first again), the dance's too (danced on), the
// rest held at their end
static FLOAT FrameAt(INDEX iClip, FLOAT t) {
  const Clip &c = _aClips[_aiClip[iClip]];
  const FLOAT fLast = (FLOAT)(c.ctFrames - 1);
  if (iClip == CL_DOWN) t = Min(t, DOWN_HOLD);
  FLOAT fF = t * _fFPS;
  if ((c.bLoop || iClip == CL_DANCE) && fLast > 0.0f) {
    fF = fmodf(fF, fLast);
    if (fF < 0.0f) fF += fLast;
    return fF;
  }
  return Clamp(fF, 0.0f, fLast);
};

static void PoseAt(INDEX iClip, FLOAT t, float *afOut) {
  const Clip &c = _aClips[_aiClip[iClip]];
  const FLOAT fF = FrameAt(iClip, t);
  const INDEX i0 = Clamp((INDEX)fF, (INDEX)0, c.ctFrames - 1), i1 = Min(i0 + 1, c.ctFrames - 1);
  const FLOAT fT = fF - (FLOAT)i0;
  const float *a = &_afSkin[(c.iFirst + i0) * _ctBones * 12], *b = &_afSkin[(c.iFirst + i1) * _ctBones * 12];
  for (INDEX k = 0; k < _ctBones * 12; k++) afOut[k] = a[k] + (b[k] - a[k]) * fT;
};

static std::vector<float> _afBones, _afFrom, _afV;
static std::vector<UBYTE> _aubC, _aubWhite;

// this frame's bones: his clip, faded in from the last (one the file hasn't: his Idle)
static void Pose(INDEX iClip, FLOAT t, INDEX iPrev, FLOAT tPrev, FLOAT fFade) {
  _afBones.resize(_ctBones * 12);
  if (_aiClip[iClip] < 0) iClip = CL_IDLE;
  PoseAt(iClip, t, &_afBones[0]);
  if (iPrev < 0 || fFade >= 1.0f || _aiClip[iPrev] < 0) return;
  _afFrom.resize(_ctBones * 12);
  PoseAt(iPrev, tPrev, &_afFrom[0]);
  const FLOAT w = fFade * fFade * (3.0f - 2.0f * fFade);
  for (INDEX k = 0; k < _ctBones * 12; k++) _afBones[k] = _afFrom[k] + (_afBones[k] - _afFrom[k]) * w;
};

static unsigned int TexGL(INDEX i) {
  if (i < 0 || i >= (INDEX)_aTex.size()) return 0;
  Tex &t = _aTex[i];
  if (t.uGL == 0 || t.ulGeneration != vmdraw::Generation()) {
    t.uGL = vmdraw::MakeTexture(t.w, t.h, &t.aubRGBA[0], true);
    t.ulGeneration = vmdraw::Generation();
  }
  return t.uGL;
};

// the posed body into the view: its middle at vAt, turned by mAll, fScale m a unit; lit by afLight and a light from above
static void DrawBody(CAnyProjection3D &aprC, const float *afProj, const float *afRange, const FLOAT3D &vAt,
  const FLOATmatrix3D &mAll, FLOAT fScale, const FLOAT *afLight) {
  static const FLOAT3D vLight = FLOAT3D(0.35f, 1.0f, 0.25f).SafeNormalize();
  const FLOAT fMiddle = _fFeet + _fRestHeight * 0.5f;
  for (size_t ip = 0; ip < _aParts.size(); ip++) {
    const Part &p = _aParts[ip];
    const INDEX ctV = p.ctVerts;
    _afV.resize(ctV * 3);
    _aubC.resize(ctV * 4);
    for (INDEX v = 0; v < ctV; v++) {
      const float px = p.afPos[v * 3], py = p.afPos[v * 3 + 1], pz = p.afPos[v * 3 + 2];
      const float nx = p.afNrm[v * 3], ny = p.afNrm[v * 3 + 1], nz = p.afNrm[v * 3 + 2];
      float x = 0.0f, y = 0.0f, z = 0.0f, mx = 0.0f, my = 0.0f, mz = 0.0f;
      for (INDEX k = 0; k < 4; k++) {
        const float w = p.afW[v * 4 + k];
        if (w <= 0.0f) continue;
        const float *M = &_afBones[p.aubBone[v * 4 + k] * 12];
        x += w * (M[0] * px + M[1] * py + M[2] * pz + M[3]);
        y += w * (M[4] * px + M[5] * py + M[6] * pz + M[7]);
        z += w * (M[8] * px + M[9] * py + M[10] * pz + M[11]);
        mx += w * (M[0] * nx + M[1] * ny + M[2] * nz);
        my += w * (M[4] * nx + M[5] * ny + M[6] * nz);
        mz += w * (M[8] * nx + M[9] * ny + M[10] * nz);
      }
      FLOAT3D vView;
      aprC->PreClip(vAt + (FLOAT3D(x, y - fMiddle, z) * fScale) * mAll, vView);
      _afV[v * 3] = vView(1);
      _afV[v * 3 + 1] = vView(2);
      _afV[v * 3 + 2] = vView(3);
      FLOAT3D vN = FLOAT3D(mx, my, mz) * mAll;
      const FLOAT fLen = vN.Length();
      const FLOAT fShade = 0.55f + 0.45f * (fLen > 1e-6f ? Max((vN / fLen) % vLight, 0.0f) : 0.5f);
      for (INDEX k = 0; k < 3; k++) _aubC[v * 4 + k] = (UBYTE)Clamp(afLight[k] * fShade * 255.0f, 0.0f, 255.0f);
      _aubC[v * 4 + 3] = 255;
    }
    vmdraw::DrawWorld(afProj, afRange, TexGL(p.iTex), &_afV[0], &p.afUV[0], &_aubC[0], ctV, &p.auIdx[0],
      (int)p.auIdx.size(), 0);
    // (the wings' glow: added over, unlit)
    if (p.iGlow >= 0) {
      if ((INDEX)_aubWhite.size() < ctV * 4) _aubWhite.assign(ctV * 4, 255);
      vmdraw::DrawWorld(afProj, afRange, TexGL(p.iGlow), &_afV[0], &p.afUV[0], &_aubWhite[0], ctV, &p.auIdx[0],
        (int)p.auIdx.size(), 1);
    }
  }
};

void OnPreDraw(void) {
  _penHidden = NULL;
  _bSamShown = FALSE;
  if (!us_bV1Body) return;
  CEntity *pen = player::Local();
  if (pen == NULL || (pen->en_ulFlags & ENF_HIDDEN)) return;
  // (his body would have been drawn: his model shown - not blown up, not put away by his own scripts)
  _bSamShown = pen->GetRenderType() == CEntity::RT_MODEL;
  pen->en_ulFlags |= ENF_HIDDEN;
  _penHidden = pen;
  _ctHidden++;
};

void OnPostDraw(void) {
  if (_penHidden == NULL) return;
  _penHidden->en_ulFlags &= ~ENF_HIDDEN;
  _penHidden = NULL;
};

static particles::LightCache _lc, _lcDebug;

void OnRenderView(CWorld &wo, CEntity *penViewer, CAnyProjection3D &apr, CDrawPort *pdp) {
  if (!us_bV1Body || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL ||
    !apr.IsPerspective()) {
    return;
  }
  CEntity *pen = player::Local();
  if (pen == NULL || penViewer == NULL || penViewer == wo.GetBackgroundViewer()) return;
  // (his own eyes: none of him seen - but the test's look at him)
  const BOOL bHis = penViewer != pen && _bSamShown;
  if (penViewer != pen) {
    _ctNotOurs++;
    _strLastViewer = penViewer->GetClass() != NULL ? penViewer->GetClass()->ec_pdecDLLClass->dec_strName : "?";
  }
  const BOOL bDebug = us_iV1Debug > 0 && penViewer == pen;
  if (!bHis && !bDebug) return;
  if (!_bTried) _bOk = Load();
  if (!_bOk) return;
  Advance();
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  const FLOAT fScale = us_fV1Height / _fRestHeight;
  const CPlacement3D pl = pen->GetLerpedPlacement();
  CMovableEntity *pme = (pen->GetPhysicsFlags() & EPF_MOVABLE) ? (CMovableEntity *)pen : NULL;
  FLOAT3D vUp(0.0f, 1.0f, 0.0f);
  if (pme != NULL && pme->en_vGravityDir.Length() > 0.5f) vUp = -pme->en_vGravityDir;
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  if (bHis) {
    // where he stands, his middle half his height over his feet
    const FLOAT3D vAt = pl.pl_PositionVector + vUp * (us_fV1Height * 0.5f);
    FLOAT3D vView;
    aprC->PreClip(vAt, vView);
    if (aprC->TestSphereToFrustum(vView, us_fV1Height) >= 0) {
      FLOATmatrix3D mAll;
      MakeRotationMatrixFast(mAll, ANGLE3D(_fYaw, 0.0f, 0.0f));
      FLOAT afLight[3] = { 0.8f, 0.8f, 0.8f };
      if (!particles::CachedLight(pdp, aprC, vAt, _lc, afLight) && _lc.bHas) {
        for (INDEX k = 0; k < 3; k++) afLight[k] = _lc.af[k];
      }
      Pose(_iClip, _tClip, _iPrevClip, _tPrev, _fFade);
      DrawBody(aprC, afProj, afRange, vAt, mAll, fScale, afLight);
      _ctDrawn++;
    }
  }
  if (bDebug) {
    // the test's look: 4.5 m ahead, his middle level with the eyes, facing him - turned, tilted
    static FLOAT _tDebug = 0.0f;
    _tDebug += 1.0f / Max(perf::Fps(), 10.0f);
    FLOATmatrix3D mHead;
    MakeRotationMatrixFast(mHead, ANGLE3D(pl.pl_OrientationAngle(1), 0.0f, 0.0f));
    const FLOAT3D vAt = pl.pl_PositionVector + FLOAT3D(0.0f, 0.0f, -4.5f) * mHead + vUp * 1.7f;
    FLOATmatrix3D mAll;
    MakeRotationMatrixFast(mAll, ANGLE3D(pl.pl_OrientationAngle(1) + 180.0f + us_fV1Turn, us_fV1Pitch, 0.0f));
    FLOAT afLight[3] = { 1.0f, 1.0f, 1.0f };
    if (!particles::CachedLight(pdp, aprC, vAt, _lcDebug, afLight) && _lcDebug.bHas) {
      for (INDEX k = 0; k < 3; k++) afLight[k] = _lcDebug.af[k];
    }
    const BOOL bClip = us_iV1Clip >= 0 && us_iV1Clip < CL_COUNT && _aiClip[us_iV1Clip] >= 0;
    if (bClip) Pose(us_iV1Clip, us_fV1Time >= 0.0f ? us_fV1Time : _tDebug, -1, 0.0f, 1.0f);
    else Pose(_iClip, _tClip, _iPrevClip, _tPrev, _fFade);
    DrawBody(aprC, afProj, afRange, vAt, mAll, fScale, afLight);
  }
  vmdraw::End();
};

CTString Status(void) {
  CTString strFile = _bOk ? CTString(0, "%d vertices, %d bones, %d clips", _ctVertsAll, _ctBones, (INDEX)_aClips.size())
    : _bTried ? CTString("NOT READ: ") + _strProblem : CTString("not read yet");
  // (Sam's body now: his model's render type - 3 a model, 5 an editor model's: put away, blown up - its own hidden flag)
  CEntity *pen = player::Local();
  const CTString strSam = pen == NULL ? CTString("none") : CTString(0, "render type %d%s", (INDEX)pen->GetRenderType(),
    (pen->en_ulFlags & ENF_HIDDEN) ? ", hidden" : "");
  return CTString(0, "v1 body %s (%s): Sam's body hidden in %lu frames (%lu left past a frame), views not his eyes %lu "
    "(the last a %s's), V1 drawn in %lu; his clip %s at %.2f s x%.2f%s; he moves %.1f m/s, %.1f up%s; Sam's body: %s",
    us_bV1Body ? "on" : "OFF", strFile.str_String, _ctHidden, _ctLeftHidden, _ctNotOurs, _strLastViewer.str_String,
    _ctDrawn, CLIP_NAMES[_iClip], _tClip, _fRate, _fFade < 1.0f && _iPrevClip >= 0 ?
    CTString(0, " (from %s)", CLIP_NAMES[_iPrevClip]).str_String : "", _fHSpeed, _fVSpeed,
    levelstats::GameEnding() ? ", the game's ending" : "", strSam.str_String);
};

}; // namespace
