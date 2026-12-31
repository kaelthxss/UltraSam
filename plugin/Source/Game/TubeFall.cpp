/* UltraSam - ULTRAKILL's drop down its red tube at a level's start, over the screen. See TubeFall.h. */
#include "StdH.h"
#include "TubeFall.h"
#include "FirstRoom.h"
#include "Usmd.h"
#include "VmDraw.h"
#include "Player.h"
#include "UsMove.h"
#include "Feel.h"
#include "Music.h"
#include "Hud.h"
#include "Viewmodel.h"
#include "Keys.h"
#include "GameTime.h"
#include "SamGame.h"
#include "SBridge.h"
#include "Physics.h"
#include "Shop.h"
#include <vector>
#include <math.h>

namespace tubefall {

INDEX us_iTubeFall = 1;
FLOAT us_fTubeTime = 1.0f;
INDEX us_bStartPut = TRUE;

// ULTRAKILL's (TubeFall.h)
static const FLOAT HALF = 5.0f;                 // u: its walls from its middle
static const FLOAT LAMP0 = 29.7f;               // u over its mouth: its lowest lamp
static const FLOAT LAMP_EVERY = 30.0f;
static const FLOAT LAMP_RANGE = 10.0f, LAMP_POWER = 5.0f;
static const FLOAT LAMP_COLOUR[3] = { 1.0f, 0.5217f, 0.2783f };
// (V1's own light - its Player's Point Light, white 0.5, range 15 - lights his gun, not its walls: ULTRAKILL's Sandbox
// fall, frames taken by the probe 2026-11-26 - the walls between its lamps black, (4, 0, 0) on average)
static const FLOAT EYE_RANGE = 15.0f, EYE_POWER = 0.0f;
static const FLOAT AMBIENT = 0.03f;             // (the same frames: its truss barely seen in the dark)
static const FLOAT LID = 11.2f;                 // u over his eyes as he starts (its first room: the lid 117.6, he 106.4)
static const FLOAT LAND = 7.1f;                 // u his eyes under its mouth as he lands (its ceiling 8 over the floor)
// (its StatsManager.Start throws him down at 100 u/s - a level begun, not come into from the last one's pit - and that's
// its fall's limit: at 100 all the way, the probe saw it, 2026-11-26 - not from rest as first thought)
static const FLOAT FALL_SPEED = 100.0f;
// ours
static const FLOAT ROW = 2.5f;                  // u between its rows of vertices (the lamps' light read at each)
static const INDEX COLUMNS = 4;                 // ...across a wall
static const FLOAT REACH = 220.0f;              // u up and down drawn - black past it, fading from 100 u
static const FLOAT FADE_FROM = 100.0f;
static const FLOAT GONE = 60.0f;                // u its mouth over his eyes: out of sight, done
static const float OVER_RANGE[2] = { 0.02f, 0.05f };   // the first room's from inside: over Sam's world, behind the gun's

enum { T_OFF, T_ARMED, T_FALL, T_RISE };
static const char *const _astrState[4] = { "off", "armed", "falling", "rising" };
static INDEX _iState = T_OFF;
static BOOL _bOff = FALSE;                      // V1 not activated: the gun, the HUD and his moves off
static BOOL _bHeldMusic = FALSE;
static BOOL _bLanded = TRUE;
static FLOAT _tmArmed = -1.0f;                  // the first tick after the load it was armed at
static DOUBLE _tmStart = 0.0;                   // the tick the fall began
static FLOAT _fDepth = 97.0f;                   // u from his eyes down to its mouth as he starts
static FLOAT _fHeading = 0.0f;
static FLOAT _tmLand = 0.0f;                    // s into it he lands
static FLOAT _fLandSpeed = 0.0f;                // u/s then
static CTString _strLast = "none";
static ULONG _ctFalls = 0, _ctDrawn = 0;
static BOOL _bPut = FALSE;                      // the level just begun has a place of its own for him: put there at his first tick in it
static CPlacement3D _plPut;
static usmd::Model _mdWall;                     // the first room's FinalFrameTB part: its texture

static FLOAT U(void) { return usmove::_settings.fUnit; };
static FLOAT Now(void) { return _pTimer->CurrentTick(); };

// (the fall: u down after t s, its speed, and the time to so far down)
static FLOAT Fallen(FLOAT t) { return t <= 0.0f ? 0.0f : FALL_SPEED * t; };
static FLOAT Speed(FLOAT t) { return FALL_SPEED; };
static FLOAT TimeFor(FLOAT s) { return s <= 0.0f ? 0.0f : s / FALL_SPEED; };

// Sam's centred message while he falls (a trigger's - Hatshepsut's "Dayr el-Bahri, Egypt, 1378 B.C."): taken off the
// screen and kept, shown when he lands for all of its time (the owner: "let it come after we've fallen out of the tube")
static CTString _strHeldMsg = "";
static FLOAT _fHeldMsgFor = 0.0f;

static void HoldMessage(CEntity *pen) {
  CTString *pstr = (CTString *)player::Prop(pen, game::PROP_CENTER_MESSAGE);
  FLOAT *ptm = (FLOAT *)player::Prop(pen, game::PROP_CENTER_MESSAGE_END);
  if (pstr == NULL || ptm == NULL || *ptm <= _pTimer->CurrentTick() || *pstr == "") return;
  _strHeldMsg = *pstr;
  _fHeldMsgFor = *ptm - _pTimer->CurrentTick();
  *ptm = 0.0f;
  US_LOG(SB_TAG " tube: Sam's message held till the landing: %s (%.1f s)\n", _strHeldMsg.str_String, _fHeldMsgFor);
};

static void ShowHeldMessage(CEntity *pen) {
  if (_strHeldMsg == "") return;
  CTString *pstr = pen != NULL ? (CTString *)player::Prop(pen, game::PROP_CENTER_MESSAGE) : NULL;
  FLOAT *ptm = pen != NULL ? (FLOAT *)player::Prop(pen, game::PROP_CENTER_MESSAGE_END) : NULL;
  if (pstr != NULL && ptm != NULL) {
    *pstr = _strHeldMsg;
    *ptm = _pTimer->CurrentTick() + _fHeldMsgFor;
    US_LOG(SB_TAG " tube: Sam's message shown at the landing: %s\n", _strHeldMsg.str_String);
  }
  _strHeldMsg = "";
};

// his eyes over its mouth t s in (landed: it goes on up at his landing's speed)
static FLOAT Height(FLOAT t) {
  if (t > _tmLand) return -LAND - _fLandSpeed * (t - _tmLand);
  return _fDepth - Fallen(t);
};

// V1 off (not activated) or on: the gun and the HUD (back on piece by piece). His moves and buttons are locked only while
// he falls (keys::SetLocked) - in a level's intro before it, his fire still skips it (Skips.h).
static void SetOff(BOOL bOff) {
  if (bOff == _bOff) return;
  _bOff = bOff;
  viewmodel::SetOff(bOff);
  if (bOff) hud::SetOff(TRUE);
  else hud::Boot();
};

static void HoldMusic(BOOL bHold) {
  if (bHold == _bHeldMusic) return;
  _bHeldMusic = bHold;
  music::Hold(bHold);
};

// ULTRAKILL's PlayerActivator.Activate: off its pit-falling, the shake and its sound, the gun, the HUD, the music
static void Activate(void) {
  SetOff(FALSE);
  keys::SetLocked(FALSE);
  HoldMusic(FALSE);
  feel::ShakeUk(1.0f);
  feel::PlayAt(feel::SND_LAND, 0.25f, 0.5f);
  _strLast = "out of its mouth: V1 activated";
  US_LOG(SB_TAG " tube: %s\n", _strLast.str_String);
};

static void Start(CEntity *pen) {
  const FLOAT tDown = Clamp(us_fTubeTime, 0.3f, 120.0f);
  _fDepth = Fallen(tDown);
  _tmLand = TimeFor(_fDepth + LAND);
  _fLandSpeed = Speed(_tmLand);
  _fHeading = pen->GetPlacement().pl_OrientationAngle(1);
  _tmStart = Now();
  _iState = T_FALL;
  _bLanded = FALSE;
  _ctFalls++;
  SetOff(TRUE);
  keys::SetLocked(TRUE);
  HoldMusic(TRUE);
  feel::HoldQuotes(pen, TRUE);
  if (!_mdWall.bTried) usmd::Load(_mdWall, "FirstRoom\\Part11_FinalFrameTB.usmd", "tube wall");
  _strLast.PrintF("falling: %.1f u to its mouth, %.2f s; lands %.2f s in at %.0f u/s", _fDepth, tDown, _tmLand, _fLandSpeed);
  US_LOG(SB_TAG " tube: %s\n", _strLast.str_String);
};

// (everything back, its effects none - the player gone, its intro never over; what it held let go)
static void Stop(CEntity *pen, const char *strWhy) {
  SetOff(FALSE);
  keys::SetLocked(FALSE);
  HoldMusic(FALSE);
  feel::TubeWind(-1.0f, 0.0f);
  ShowHeldMessage(pen);
  feel::HoldQuotes(pen, FALSE);
  _iState = T_OFF;
  _bLanded = TRUE;
  _strLast = strWhy;
};

void Reset(CWorld *pwo, const CTFileName &fnmWorld) {
  // (the music's hold set again for this world by the first room's Reset before us: ours forgotten, not let go)
  _bHeldMusic = FALSE;
  if (_iState != T_OFF || _bOff) {
    SetOff(FALSE);
    keys::SetLocked(FALSE);
    feel::TubeWind(-1.0f, 0.0f);
  }
  // (the last world's held message and line: gone with it)
  _strHeldMsg = "";
  feel::HoldQuotes(NULL, FALSE);
  _iState = T_OFF;
  _bLanded = TRUE;
  _tmArmed = -1.0f;
  _bPut = us_bStartPut && pwo != NULL && fnmWorld.FileExt() == ".wld" && shop::PutAt(fnmWorld.FileName(), _plPut);
  // (a level's own start - its .wld; a save's load gives the save)
  if (us_iTubeFall <= 0 || pwo == NULL || fnmWorld.FileExt() != ".wld") {
    _strLast = "not a level's start";
    return;
  }
  const CTString strLevel = fnmWorld.FileName();
  if (us_iTubeFall == 1 && strLevel != "01_Hatshepsut" && strLevel != "1_1_Palenque") {
    _strLast.PrintF("%s: not a campaign's first", strLevel.str_String);
    return;
  }
  if (firstroom::Here()) {
    _strLast.PrintF("%s: the first room's own pit instead", strLevel.str_String);
    return;
  }
  _iState = T_ARMED;
  SetOff(TRUE);
  HoldMusic(TRUE);
  feel::HoldQuotes(NULL, TRUE);
  _strLast.PrintF("%s: armed", strLevel.str_String);
  US_LOG(SB_TAG " tube: %s\n", _strLast.str_String);
};

void OnStep(CEntity *pen) {
  const BOOL bAlive = pen != NULL && (pen->GetFlags() & ENF_ALIVE);
  if (_bPut && bAlive && player::PropEntity(pen, player::PROP_CAMERA) == NULL && player::PropEntity(pen, player::PROP_ACTION_MARKER) == NULL) {
    _bPut = FALSE;
    const FLOAT3D vWas = pen->GetPlacement().pl_PositionVector, v0(0, 0, 0);
    physics::PlaceNow(pen, _plPut, &v0);
    US_LOG(SB_TAG " start: V1 put at %.1f %.1f %.1f, not at Sam's %.1f %.1f %.1f\n", _plPut.pl_PositionVector(1), _plPut.pl_PositionVector(2),
      _plPut.pl_PositionVector(3), vWas(1), vWas(2), vWas(3));
  }
  if (_iState == T_OFF) return;
  if (_iState == T_ARMED) {
    if (_tmArmed < 0.0f) _tmArmed = Now();
    if (bAlive) HoldMessage(pen);
    // (no player in it yet - the level's first ticks -, or in its intro and walk-in - a camera's, an action marker's:
    // waiting, never for long. Hatshepsut's own start had it let go at its first tick, 2026-11-26)
    if (!bAlive || player::PropEntity(pen, player::PROP_CAMERA) != NULL ||
      player::PropEntity(pen, player::PROP_ACTION_MARKER) != NULL) {
      if (Now() - _tmArmed > 300.0f) Stop(bAlive ? pen : NULL, "let go: the level's intro never ended");
      return;
    }
    Start(pen);
    return;
  }
  if (!bAlive) {
    Stop(NULL, "stopped: no player alive");
    return;
  }
  if (!_bLanded) HoldMessage(pen);
  const FLOAT t = Now() - (FLOAT)_tmStart;
  const FLOAT h = Height(t);
  // its wind as he falls (not activated: |v|/240 loud, |v|/120 high, over 20 u/s)
  if (!_bLanded) {
    const FLOAT v = t <= _tmLand ? Speed(t) : _fLandSpeed;
    feel::TubeWind(v > 20.0f ? v / 240.0f : 0.0f, v / 120.0f);
  }
  if (_bOff && h <= 0.0f) Activate();
  if (!_bLanded && t >= _tmLand) {
    _bLanded = TRUE;
    feel::TubeWind(-1.0f, 0.0f);
    feel::TubeLanding(_fLandSpeed);
    // (the owner: Sam's message and his "Ready for battle!" not till he's landed)
    ShowHeldMessage(pen);
    feel::HoldQuotes(pen, FALSE);
    _iState = T_RISE;
    _strLast.PrintF("landed at %.0f u/s", _fLandSpeed);
    US_LOG(SB_TAG " tube: %s\n", _strLast.str_String);
  }
  if (_iState == T_RISE && h < -GONE) {
    _iState = T_OFF;
    _strLast = "done: out of sight";
    US_LOG(SB_TAG " tube: %s\n", _strLast.str_String);
  }
};

BOOL Holding(void) { return _iState == T_ARMED || (_iState == T_FALL && _bOff); };

void StartHere(CEntity *pen) {
  if (pen == NULL) return;
  Start(pen);
};

// ---- its picture

static std::vector<float> _afV, _afUV;
static std::vector<UBYTE> _aubC;
static std::vector<unsigned int> _auI;
static std::vector<float> _afVB;
static std::vector<UBYTE> _aubB;
static std::vector<unsigned int> _auIB;

static FLOAT Atten(FLOAT d, FLOAT fRange) {
  const FLOAT r = d / fRange;
  return r >= 1.0f ? 0.0f : 1.0f / (1.0f + 25.0f * r * r);
};

// (the light at a point of its - its own axes: x across, y up from its mouth, z - its surface's normal n, the eyes at
// (0, h, 0): Unity's point lights, its falloff 1 / (1 + 25 r^2) to the range, times the cosine)
static void LightAt(const FLOAT3D &p, const FLOAT3D &n, FLOAT h, FLOAT afC[3]) {
  afC[0] = afC[1] = afC[2] = AMBIENT;
  {
    const FLOAT3D l = FLOAT3D(0, h, 0) - p;
    const FLOAT d = l.Length();
    if (d > 0.01f) {
      const FLOAT f = EYE_POWER * Atten(d, EYE_RANGE) * Max((l % n) / d, 0.0f);
      for (INDEX c = 0; c < 3; c++) afC[c] += f;
    }
  }
  const FLOAT fTop = _fDepth + LID;
  INDEX k = (INDEX)floorf((p(2) - LAMP_RANGE - LAMP0) / LAMP_EVERY);
  if (k < 0) k = 0;
  for (;; k++) {
    const FLOAT y = LAMP0 + k * LAMP_EVERY;
    if (y > p(2) + LAMP_RANGE || y > fTop) break;
    const FLOAT3D l = FLOAT3D(0, y, 0) - p;
    const FLOAT d = l.Length();
    if (d < 0.01f || d >= LAMP_RANGE) continue;
    const FLOAT f = LAMP_POWER * Atten(d, LAMP_RANGE) * Max((l % n) / d, 0.0f);
    for (INDEX c = 0; c < 3; c++) afC[c] += f * LAMP_COLOUR[c];
  }
  // (far up or down: into black)
  const FLOAT fFade = Clamp(1.0f - (Abs(p(2) - h) - FADE_FROM) / (REACH - FADE_FROM), 0.0f, 1.0f);
  for (INDEX c = 0; c < 3; c++) afC[c] *= fFade;
};

// (a vertex of its: where it is now in the view's space - its eyes' place in the world, his heading turning it)
static void Put(CAnyProjection3D &aprC, const FLOAT3D &vEye, const FLOATmatrix3D &m, const FLOAT3D &p, FLOAT h,
  std::vector<float> &af) {
  FLOAT3D vView;
  aprC->PreClip(vEye + (FLOAT3D(p(1), p(2) - h, p(3)) * U()) * m, vView);
  af.push_back(vView(1));
  af.push_back(vView(2));
  af.push_back(vView(3));
};

static void Colour(std::vector<UBYTE> &aub, const FLOAT afC[3], BOOL bTextured) {
  // (no texture - its file not made: the truss's dark red in its place)
  static const FLOAT afBare[3] = { 0.45f, 0.12f, 0.12f };
  for (INDEX c = 0; c < 3; c++) aub.push_back((UBYTE)Clamp(afC[c] * (bTextured ? 1.0f : afBare[c]) * 255.0f, 0.0f, 255.0f));
  aub.push_back(255);
};

// its four walls from inside, each from its left: a corner (x, z), the way along it, its normal in
static const FLOAT WALLS[4][6] = {
  { -HALF, -HALF, 1.0f, 0.0f, 0.0f, 1.0f },
  { HALF, -HALF, 0.0f, 1.0f, -1.0f, 0.0f },
  { HALF, HALF, -1.0f, 0.0f, 0.0f, -1.0f },
  { -HALF, HALF, 0.0f, -1.0f, 1.0f, 0.0f },
};

void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp) {
  if ((_iState != T_FALL && _iState != T_RISE) || pdp == NULL || !vmdraw::Ready() || _pGfx == NULL ||
    _pGfx->GetCurrentAPI() != GAT_OGL || !apr.IsPerspective()) return;
  const FLOAT t = Max((FLOAT)(gametime::Drawn() - _tmStart), 0.0f);
  const FLOAT h = Height(t);
  const FLOAT fTop = _fDepth + LID;
  const FLOAT y0 = Max(0.0f, h - REACH), y1 = Min(fTop, h + REACH);
  if (y1 <= y0 + 0.01f) return;
  const FLOAT3D vEye = apr->pr_ViewerPlacement.pl_PositionVector;
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, ANGLE3D(_fHeading, 0, 0));
  CAnyProjection3D aprC = apr;
  aprC->ObjectPlacementL() = CPlacement3D(FLOAT3D(0, 0, 0), ANGLE3D(0, 0, 0));
  aprC->DepthBufferFarL() = aprC->pr_fDepthBufferNear + (aprC->pr_fDepthBufferFar - aprC->pr_fDepthBufferNear) * 0.9f;
  aprC->Prepare();
  float afProj[16], afRange[2];
  BeginModelRenderingView(aprC, pdp);
  vmdraw::ReadProjection(afProj, afRange);
  EndModelRenderingView();
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  const unsigned int uTex = _mdWall.bOk ? usmd::Texture(_mdWall) : 0;
  const BOOL bTex = uTex != 0;
  _afV.clear();
  _afUV.clear();
  _aubC.clear();
  _auI.clear();
  // its rows: the ends, and every ROW of its own between (fixed on it - its light and texture go up with it)
  static std::vector<FLOAT> afY;
  afY.clear();
  afY.push_back(y0);
  for (FLOAT y = (floorf(y0 / ROW) + 1.0f) * ROW; y < y1 - 0.01f; y += ROW) afY.push_back(y);
  afY.push_back(y1);
  const INDEX ctRows = (INDEX)afY.size();
  FLOAT afC[3];
  for (INDEX w = 0; w < 4; w++) {
    const FLOAT *pw = WALLS[w];
    const FLOAT3D n(pw[4], 0.0f, pw[5]);
    const unsigned int iBase = (unsigned int)(_afV.size() / 3);
    for (INDEX r = 0; r < ctRows; r++) {
      for (INDEX c = 0; c <= COLUMNS; c++) {
        const FLOAT s = c * (2.0f * HALF / COLUMNS);
        const FLOAT3D p(pw[0] + pw[2] * s, afY[r], pw[1] + pw[3] * s);
        Put(aprC, vEye, m, p, h, _afV);
        // (its texture's long way up it, 10 u a repeat; across, 5 u - as the first room's pit has it)
        _afUV.push_back(-p(2) / 10.0f);
        _afUV.push_back(s / 5.0f);
        LightAt(p, n, h, afC);
        Colour(_aubC, afC, bTex);
      }
    }
    for (INDEX r = 0; r + 1 < ctRows; r++) {
      for (INDEX c = 0; c < COLUMNS; c++) {
        const unsigned int a = iBase + r * (COLUMNS + 1) + c, b = a + 1, d = a + (COLUMNS + 1), e = d + 1;
        _auI.push_back(a); _auI.push_back(b); _auI.push_back(e);
        _auI.push_back(a); _auI.push_back(e); _auI.push_back(d);
      }
    }
  }
  // its lid, when it's within reach
  if (y1 >= fTop - 0.01f) {
    const FLOAT3D n(0.0f, -1.0f, 0.0f);
    const unsigned int iBase = (unsigned int)(_afV.size() / 3);
    static const FLOAT aCorner[4][2] = { { -HALF, -HALF }, { HALF, -HALF }, { HALF, HALF }, { -HALF, HALF } };
    for (INDEX i = 0; i < 4; i++) {
      const FLOAT3D p(aCorner[i][0], fTop, aCorner[i][1]);
      Put(aprC, vEye, m, p, h, _afV);
      _afUV.push_back(p(1) / 10.0f);
      _afUV.push_back(p(3) / 5.0f);
      LightAt(p, n, h, afC);
      Colour(_aubC, afC, bTex);
    }
    _auI.push_back(iBase); _auI.push_back(iBase + 1); _auI.push_back(iBase + 2);
    _auI.push_back(iBase); _auI.push_back(iBase + 2); _auI.push_back(iBase + 3);
  }
  vmdraw::DrawWorld(afProj, OVER_RANGE, uTex, &_afV[0], &_afUV[0], &_aubC[0], (int)(_afV.size() / 3), &_auI[0],
    (int)_auI.size(), 0);
  // black past its reach: a cap where it's cut (its mouth farther down, its lid farther up)
  _afVB.clear();
  _aubB.clear();
  _auIB.clear();
  for (INDEX iEnd = 0; iEnd < 2; iEnd++) {
    const FLOAT y = iEnd == 0 ? y0 : y1;
    if (iEnd == 0 ? y0 <= 0.01f : y1 >= fTop - 0.01f) continue;
    const unsigned int iBase = (unsigned int)(_afVB.size() / 3);
    static const FLOAT aCorner[4][2] = { { -HALF, -HALF }, { HALF, -HALF }, { HALF, HALF }, { -HALF, HALF } };
    for (INDEX i = 0; i < 4; i++) {
      Put(aprC, vEye, m, FLOAT3D(aCorner[i][0], y, aCorner[i][1]), h, _afVB);
      for (INDEX c = 0; c < 3; c++) _aubB.push_back(0);
      _aubB.push_back(255);
    }
    _auIB.push_back(iBase); _auIB.push_back(iBase + 1); _auIB.push_back(iBase + 2);
    _auIB.push_back(iBase); _auIB.push_back(iBase + 2); _auIB.push_back(iBase + 3);
  }
  if (!_auIB.empty()) {
    static std::vector<float> afUV0;
    afUV0.assign(_afVB.size() / 3 * 2, 0.0f);
    vmdraw::DrawWorld(afProj, OVER_RANGE, 0, &_afVB[0], &afUV0[0], &_aubB[0], (int)(_afVB.size() / 3), &_auIB[0],
      (int)_auIB.size(), 0);
  }
  vmdraw::End();
  _ctDrawn++;
};

CTString Status(void) {
  CTString str;
  str.PrintF("tube: %s, %s; V1 %s, keys %s, music %s (us_iTubeFall %d, %.1f s; falls %lu, frames %lu; its wall's "
    "texture %s)", _astrState[_iState], _strLast.str_String, _bOff ? "off" : "on", keys::Locked() ? "locked" : "free",
    _bHeldMusic ? "held" : "free", us_iTubeFall, us_fTubeTime, _ctFalls, _ctDrawn, _mdWall.bOk ? "read" : _mdWall.bTried ?
    "MISSING" : "not read yet");
  return str;
};

}; // namespace
