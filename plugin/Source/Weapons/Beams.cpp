/* UltraSam - ULTRAKILL's revolver beams seen. See Beams.h. */
#include "StdH.h"
#include "Aim.h"
#include "Beams.h"
#include "DualWield.h"
#include "VmDraw.h"
#include "UsMove.h"
#include "SBridge.h"
#include "Viewmodel.h"
#include "Lights.h"
#include "UsWeapons.h"
#include "Tga.h"
#include "GameTime.h"
#include "Nailgun.h"
#include "Particles.h"
#include <stdlib.h>
#include <map>
#include <string>
#include <vector>

namespace beams {

INDEX us_bBeams = TRUE;
FLOAT us_fBeamThin = 1.5f;

struct Beam {
  FLOAT3D vStart, vEnd;   // world, m
  DOUBLE tmStart;         // (as drawn - gametime::Drawn)
  FLOAT fWidth;           // ULTRAKILL's units at the start
  UBYTE aubEnd[3];        // its colour at the far end (white at the gun)
};
static Beam _abm[8];
static INDEX _ctBeams = 0;
struct Flare {
  FLOAT3D vAt;
  DOUBLE tmStart;         // (as drawn - gametime::Drawn)
  FLOAT fSize, fRate, fAlpha;
  const char *strTexture;
  BOOL bDouble;           // a second star in it, turned 45 degrees, 0.75 of it, not fading (only shrinking with it)
  BOOL bAdded;            // its material Additive (the harpoon's Beeper), not Sprites/Default
  FLOAT fTurn;            // degrees: its SpriteController's random turn (us_iUkLooks)
};
static Flare _afl[8];
static INDEX _ctFlares = 0;
static ULONG _ctFired = 0, _ctDrawn = 0;
static BOOL _bLogged = FALSE;


FLOAT3D Muzzle(CEntity *pen) {
  const CPlacement3D plView = aim::Seen(pen, TRUE);
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, plView.pl_OrientationAngle);
  // (ahead, right and down of the eyes as the revolver's ShootPoint hangs in its camera: 2.26, 0.31, -0.32 of
  // ULTRAKILL's units at rest)
  const FLOAT u = usmove::_settings.fUnit;
  // (a Dual Wield copy's: its own - DualWield.h)
  return plView.pl_PositionVector + FLOAT3D(dualwield::Right(0.31f) * u, -0.32f * u, -2.26f * u) * m;
};

// The muzzle flash of a beam from the gun: its prefab's MuzzleFlash, set facing the camera by RevolverBeam's code - its
// muzzleflash sprite (0.32 u) under its scale, shrinking and fading by its SpriteController (D-024, their numbers; the
// owner, 2026-10-26: "the charged shot has a blue star, ours none - and the alternative's is another"):
//   Revolver Beam - muzzleflash x 8 = 2.56 u, 10 a second (ours was 1.28: half of it read for the whole);
//   Revolver Beam Alternative - x 12 = 3.84 u, 5 a second, two stars (the second turned 45 degrees, 0.75 of it);
//   Revolver Beam Super (the Piercer's charged one) - muzzleflashblue x 18 = 5.76 u, 5 a second; its Alternative two;
//   Revolver Beam Sharp - muzzleflashnailgun x 18, 5 a second; its Alternative two.
static void MuzzleFlash(const FLOAT3D &vAt, BOOL bSuper, BOOL bAlt) {
  if (bSuper == BEAM_SUPER) Flash(vAt, "muzzleflashblue.tga", 0.32f * 18.0f, 5.0f, 1.0f, bAlt);
  else if (bSuper == BEAM_SHARP) Flash(vAt, "muzzleflashnailgun.tga", 0.32f * 18.0f, 5.0f, 1.0f, bAlt);
  else if (bAlt) Flash(vAt, "muzzleflash.tga", 0.32f * 12.0f, 5.0f, 1.0f, TRUE);
  else Flash(vAt, "muzzleflash.tga", 0.32f * 8.0f, 10.0f, 1.0f);
};

void Fire(CEntity *pen, const FLOAT3D &vEnd, BOOL bSuper) {
  if (pen == NULL) return;
  const FLOAT3D vStart = Muzzle(pen);
  FireFrom(vStart, vEnd, bSuper);
  MuzzleFlash(vStart, bSuper, weapons::InHandAlt());
};

void FireFrom(const FLOAT3D &vStart, const FLOAT3D &vEnd, BOOL bSuper) {
  // (every hitscan beam of ours passes here - the revolvers', the coins', the railcannons': the magnets on its line
  // broken, as their Breakable is by any RevolverBeam - its thickness its kind's (D-074): the plain 0.4 u, the charged
  // and the Sharpshooter's 0.6, the railcannons' 1.2)
  const FLOAT fBeamR = bSuper == BEAM_RAIL || bSuper == BEAM_MALICE ? 1.2f : bSuper == BEAM_SUPER || bSuper == BEAM_SHARP ?
    0.6f : 0.4f;
  nailgun::ShootMagnets(vStart, vEnd, fBeamR);
  if (_ctBeams >= (INDEX)ARRAYCOUNT(_abm)) {
    for (INDEX i = 1; i < _ctBeams; i++) _abm[i - 1] = _abm[i];
    _ctBeams--;
  }
  // (its Revolver Beam's light where it starts - the muzzle, or the coin it goes on from: 5 u warm, the charged one's
  // 10 u cyan; intensity 20, down 100 a second as the beam fades)
  // (the Sharpshooter's - Revolver Beam Sharp: 10 u red; its line the super's width, red at the end)
  // (the railcannons' - Railcannon Beam: its light 0.27, 0.88, 1 at 10 u; the Malicious' 1, 0.58, 0)
  if (bSuper == BEAM_RAIL) lights::Flash(vStart, 0.27f, 0.88f, 1.0f, 10.0f, 20.0f, lights::F_INTENSITY, 100.0f, 1.0f);
  else if (bSuper == BEAM_MALICE) lights::Flash(vStart, 1.0f, 0.58f, 0.0f, 10.0f, 20.0f, lights::F_INTENSITY, 100.0f, 1.0f);
  else if (bSuper == BEAM_SHARP) lights::Flash(vStart, 1.0f, 0.235f, 0.235f, 10.0f, 20.0f, lights::F_INTENSITY, 100.0f, 1.0f);
  else if (bSuper) lights::Flash(vStart, 0.269f, 0.88f, 1.0f, 10.0f, 20.0f, lights::F_INTENSITY, 100.0f, 1.0f);
  else lights::Flash(vStart, 1.0f, 0.936f, 0.665f, 5.0f, 20.0f, lights::F_INTENSITY, 100.0f, 1.0f);
  Beam &b = _abm[_ctBeams++];
  b.vStart = vStart;
  b.vEnd = vEnd;
  b.tmStart = gametime::Drawn();
  b.fWidth = bSuper == BEAM_RAIL || bSuper == BEAM_MALICE ? 1.0f : bSuper ? 0.5f : 0.25f;
  // (the gradients' far keys: yellow 1, 0.807, 0; the super's cyan 0, 0.834, 1)
  b.aubEnd[0] = bSuper == BEAM_MALICE ? 255 : bSuper == BEAM_RAIL ? 0 : bSuper == BEAM_SHARP ? 255 : bSuper ? 0 : 255;
  b.aubEnd[1] = bSuper == BEAM_MALICE ? 161 : bSuper == BEAM_RAIL ? 212 : bSuper == BEAM_SHARP ? 60 : bSuper ? 213 : 206;
  b.aubEnd[2] = bSuper == BEAM_MALICE ? 0 : bSuper == BEAM_RAIL ? 255 : bSuper == BEAM_SHARP ? 60 : bSuper ? 255 : 0;
  _ctFired++;
};

void Flash(const FLOAT3D &vAt, const char *strTexture, FLOAT fSize, FLOAT fRate, FLOAT fAlpha, BOOL bDouble, BOOL bAdded) {
  if (_ctFlares >= (INDEX)ARRAYCOUNT(_afl)) {
    for (INDEX i = 1; i < _ctFlares; i++) _afl[i - 1] = _afl[i];
    _ctFlares--;
  }
  Flare &f = _afl[_ctFlares++];
  f.vAt = vAt;
  f.tmStart = gametime::Drawn();
  f.fSize = fSize;
  f.fRate = fRate;
  f.fAlpha = fAlpha;
  f.strTexture = strTexture;
  f.bDouble = bDouble;
  f.bAdded = bAdded;
  f.fTurn = 360.0f * rand() / (FLOAT)RAND_MAX;
};

// a flash's picture: the gun in hand's own (its viewmodel's), else read from the viewmodels' folder - the gun in hand's
// list hasn't the others' (the Piercer's charged star, muzzleflashblue, is in none; the Sharpshooter's is the nailgun's:
// with a revolver in hand neither was drawn)
struct FlashTex { unsigned int u; ULONG ulGen; BOOL bTried; };
static std::map<std::string, FlashTex> _mapFlashTex;

static unsigned int FlashGL(const char *strFile) {
  const unsigned int uOwn = viewmodel::TextureGL(strFile);
  if (uOwn != 0) return uOwn;
  FlashTex &t = _mapFlashTex[strFile];
  if (t.ulGen == vmdraw::Generation() && (t.u != 0 || t.bTried)) return t.u;
  t.bTried = TRUE;
  t.ulGen = vmdraw::Generation();
  INDEX w = 0, h = 0;
  std::vector<UBYTE> aub;
  // (the shotgun's, read by its Sam's-way flash too, is the particles')
  const BOOL bRead = tga::Read(_fnmApplicationPath + "Mods\\UltraSam\\Viewmodels\\" + strFile, w, h, aub) ||
    tga::Read(_fnmApplicationPath + "Mods\\UltraSam\\Particles\\" + strFile, w, h, aub);
  t.u = bRead && !aub.empty() ? vmdraw::MakeTexture(w, h, &aub[0], true) : 0;
  return t.u;
};

// a square of half a side r about s on the screen, turned so (degrees)
static void Corners(float *af, const FLOAT3D &s, FLOAT r, FLOAT fTurn) {
  const FLOAT fC = Cos(fTurn) * r, fS = Sin(fTurn) * r;
  static const FLOAT afX[4] = { -1, 1, -1, 1 }, afY[4] = { -1, -1, 1, 1 };
  for (INDEX k = 0; k < 4; k++) {
    af[k * 3] = s(1) + afX[k] * fC - afY[k] * fS;
    af[k * 3 + 1] = s(2) + afX[k] * fS + afY[k] * fC;
    af[k * 3 + 2] = 0.0f;
  }
};

// the flashes alone: each a sprite at its point, facing the view, shrinking and fading. ULTRAKILL's are SpriteRenderers of
// Sprites/Default, blended by their alpha, each turned any way by its SpriteController's randomRotation (seen in its frames
// and its data, 2026-12-03: over a bright sky a star is yellow there, not white); us_iUkLooks 0 - added, upright, as before
static void DrawFlares(CAnyProjection3D &aprB, const float *afOrtho, FLOAT fFocal, int h, DOUBLE tmNow) {
  const FLOAT u = usmove::_settings.fUnit;
  INDEX ctAlive = 0;
  for (INDEX i = 0; i < _ctFlares; i++) {
    const Flare &f = _afl[i];
    // (the time gone back - a save loaded: gone. Its age below 0 grew it instead - the Sharpshooter's star tens of times
    // its size, facing the view wherever he went till the time came back to it: the owner, 2026-10-27, "it follows me")
    if (tmNow < f.tmStart - 0.001) continue;
    const FLOAT fLeft = 1.0f - (FLOAT)(tmNow - f.tmStart) * f.fRate;
    if (fLeft <= 0.0f) continue;
    _afl[ctAlive++] = f;
    FLOAT3D v, s;
    aprB->PreClip(f.vAt, v);
    if (v(3) > -0.05f) continue;
    aprB->PostClip(v, s);
    s(2) = h - s(2);
    const unsigned int uTex = FlashGL(f.strTexture);
    if (uTex == 0) continue;
    const BOOL bUk = particles::us_iUkLooks != 0;
    const int iMode = bUk && !f.bAdded ? 4 : 3;
    const FLOAT fTurn = bUk ? f.fTurn : 0.0f;
    const FLOAT r = f.fSize * 0.5f * u * fLeft * fFocal / -v(3);
    const float afFUV[8] = { 0, 1, 1, 1, 0, 0, 1, 0 };
    const unsigned int auF[6] = { 0, 1, 2, 2, 1, 3 };
    // (the second star first, under it: turned 45 degrees, 0.75 of it - its own alpha whole, only its parent fades)
    if (f.bDouble) {
      float afF2[12];
      Corners(afF2, s, r * 0.75f, fTurn + 45.0f);
      const UBYTE ubA2 = (UBYTE)Clamp(f.fAlpha * 255.0f, 0.0f, 255.0f);
      const UBYTE aubF2[16] = { 255, 255, 255, ubA2,  255, 255, 255, ubA2,  255, 255, 255, ubA2,  255, 255, 255, ubA2 };
      vmdraw::Draw(afOrtho, uTex, afF2, afFUV, aubF2, 4, auF, 6, iMode);
    }
    float afF[12];
    Corners(afF, s, r, fTurn);
    const UBYTE ubA = (UBYTE)Clamp(fLeft * f.fAlpha * 255.0f, 0.0f, 255.0f);
    const UBYTE aubF[16] = { 255, 255, 255, ubA,  255, 255, 255, ubA,  255, 255, 255, ubA,  255, 255, 255, ubA };
    vmdraw::Draw(afOrtho, uTex, afF, afFUV, aubF, 4, auF, 6, iMode);
  }
  _ctFlares = ctAlive;
};

void Draw(CAnyProjection3D &apr, int w, int h) {
  if (!us_bBeams || (_ctBeams == 0 && _ctFlares == 0) || w <= 0 || h <= 0) return;
  const DOUBLE tmNow = gametime::Drawn();
  const FLOAT u = usmove::_settings.fUnit;
  // the screen as GL's ortho, the drawport's pixels (y up, as the projection gives them)
  const float afOrtho[16] = { 2.0f / w, 0, 0, 0,  0, 2.0f / h, 0, 0,  0, 0, -1, 0,  -1, -1, 0, 1 };
  CAnyProjection3D aprB = apr;
  aprB->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprB->Prepare();
  // (the view's focal length in pixels: a width at a depth on the screen - from the prepared copy: the projection
  // given here hasn't its ratios set)
  CPerspectiveProjection3D &ppr = *((CPerspectiveProjection3D *)(CProjection3D *)aprB);
  const FLOAT fFocal = Abs(ppr.ppr_PerspectiveRatios(1));
  INDEX ctAlive = 0;
  for (INDEX i = 0; i < _ctBeams; i++) {
    Beam &b = _abm[i];
    // (the time gone back - a save loaded: gone, not wider and wider)
    if (tmNow < b.tmStart - 0.001) continue;
    const FLOAT fWidth = b.fWidth - (FLOAT)(tmNow - b.tmStart) * Max(us_fBeamThin, 0.01f);
    if (fWidth <= 0.0f) continue;
    _abm[ctAlive++] = b;
    // both ends in the view's space; the far one pulled in front of the near plane if behind
    FLOAT3D v0, v1;
    aprB->PreClip(b.vStart, v0);
    aprB->PreClip(b.vEnd, v1);
    const FLOAT fNear = -0.05f;
    if (v0(3) > fNear && v1(3) > fNear) continue;
    if (v0(3) > fNear) v0 = v1 + (v0 - v1) * ((fNear - v1(3)) / (v0(3) - v1(3)));
    if (v1(3) > fNear) v1 = v0 + (v1 - v0) * ((fNear - v0(3)) / (v1(3) - v0(3)));
    FLOAT3D s0, s1;
    aprB->PostClip(v0, s0);
    aprB->PostClip(v1, s1);
    // (the projection's screen y goes down from the top here; GL's ortho up from the bottom)
    s0(2) = h - s0(2);
    s1(2) = h - s1(2);
    // the ribbon across the line on the screen, as wide as fWidth (ULTRAKILL units) at each end's depth
    FLOAT2D d(s1(1) - s0(1), s1(2) - s0(2));
    const FLOAT fLen = Sqrt(d(1) * d(1) + d(2) * d(2));
    if (fLen < 0.5f) continue;
    const FLOAT2D n(-d(2) / fLen, d(1) / fLen);
    const FLOAT h0 = Max(fWidth * u * fFocal / -v0(3) * 0.5f, 0.6f), h1 = Max(fWidth * u * fFocal / -v1(3) * 0.5f, 0.6f);
    const float afPos[12] = {
      s0(1) + n(1) * h0, s0(2) + n(2) * h0, 0,  s0(1) - n(1) * h0, s0(2) - n(2) * h0, 0,
      s1(1) + n(1) * h1, s1(2) + n(2) * h1, 0,  s1(1) - n(1) * h1, s1(2) - n(2) * h1, 0 };
    const float afUV[8] = { 0, 0, 0, 1, 1, 0, 1, 1 };
    const UBYTE aubCol[16] = { 255, 255, 255, 255,  255, 255, 255, 255,
      b.aubEnd[0], b.aubEnd[1], b.aubEnd[2], 255,  b.aubEnd[0], b.aubEnd[1], b.aubEnd[2], 255 };
    const unsigned int auIdx[6] = { 0, 1, 2, 2, 1, 3 };
    vmdraw::Draw(afOrtho, 0, afPos, afUV, aubCol, 4, auIdx, 6, 2);
    _ctDrawn++;
    if (!_bLogged) {
      _bLogged = TRUE;
      US_LOG(SB_TAG " beam drawn: screen %.0f %.0f -> %.0f %.0f, half widths %.1f %.1f px (view %dx%d, focal %.1f)\n",
        s0(1), s0(2), s1(1), s1(2), h0, h1, w, h, fFocal);
    }
  }
  _ctBeams = ctAlive;
  // (the flashes over the beams: a beam's muzzle flash over its start)
  DrawFlares(aprB, afOrtho, fFocal, h, tmNow);
};

void Reset(void) {
  _ctBeams = 0;
  _ctFlares = 0;
};

ULONG Count(void) { return _ctFired; };
ULONG Drawn(void) { return _ctDrawn; };

}; // namespace
