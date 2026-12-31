/* UltraSam - V1's HUD. See Hud.h; the layout's numbers are ULTRAKILL's prefabs' (its RectTransforms, canvas units). */
#include "StdH.h"
#include "RealTime.h"
#include "Bosses.h"
#include "Aim.h"
#include "Rail.h"
#include "LevelName.h"
#include "DamageDebug.h"
#include "HitLog.h"
#include "Rockets.h"
#include "Gasoline.h"
#include "Hud.h"
#include "DualWield.h"
#include "Style.h"
#include "Damage.h"
#include "Fist.h"
#include "UsMove.h"
#include "Movement.h"
#include "UsWeapons.h"
#include "Death.h"
#include "Player.h"
#include "VmDraw.h"
#include "Cannon.h"
#include "Feel.h"
#include "Tga.h"
#include "SBridge.h"
#include "ShellVar.h"
#include "Music.h"
#include "Physics.h"
#include "EndWindow.h"
#include "GameTime.h"
#include "Perf.h"
#include "SamGame.h"
#include "Finite.h"
#include <Extras/XGizmo/Objects/StructPtr.h>
#include <vector>
#include <math.h>
#include <stdio.h>

namespace hud {

INDEX us_bHud = TRUE;
FLOAT us_fHudSway = 1.0f;
INDEX us_bHudSwayUk = TRUE;
INDEX us_bShowSpeed = TRUE;
// its speedometer's kind (ULTRAKILL's option "speedometer"): 1 the whole speed "u/s", 2 along the floor "hu/s", 3 up and
// down "vu/s" - 2 the owner's in his ULTRAKILL (the audit, 2026-10-20)
INDEX us_iSpeedType = 2;

// ---- its colours (ColorBlindSettings): the variants', the health bar's, the stamina's
static const COLOR VARIANT[4] = { 0x40E7FFFF, 0x44FF45FF, 0xFF3C3CFF, 0xFFDF3CFF };
static const COLOR HP = 0xFF0000FF, HP_AFTER = 0xFF6400FF, HP_ANTI = 0x595959FF, HP_OVER = 0x00FF01FF;
static const COLOR STAMINA = 0x00DFFFFF, STAMINA_CHARGING = 0x00DFFF99, STAMINA_EMPTY = 0xFF0000FF;

// ---- pictures and the font (Mods/UltraSam/Hud, tools/extract_hud.py; the cannon's - ours - tools/draw_cannon_icon.py)
struct Pic { BOOL bTried, bOk; INDEX w, h; std::vector<UBYTE> aub; unsigned int uGL; ULONG ulGeneration; };
enum { PIC_RANK0 = 0, PIC_PIERCER = 8, PIC_PIERCERGLOW, PIC_MARKSMAN, PIC_MARKSMANGLOW, PIC_FEEDBACKER, PIC_RING, PIC_FONT,
  PIC_CANNON, PIC_CANNONGLOW, PIC_SHOTGUN, PIC_SHOTGUNGLOW, PIC_ROCKET, PIC_ROCKETGLOW, PIC_FLAMER, PIC_FLAMERGLOW,
  PIC_SHARP, PIC_SHARPGLOW, PIC_PUMP, PIC_PUMPGLOW, PIC_SAW, PIC_SAWGLOW,
  PIC_APIERCER, PIC_APIERCERGLOW, PIC_AMARKSMAN, PIC_AMARKSMANGLOW, PIC_ASHARP, PIC_ASHARPGLOW,
  PIC_NAILMAG, PIC_NAILMAGGLOW, PIC_NAILHEAT, PIC_NAILHEATGLOW, PIC_NAILZAP, PIC_NAILZAPGLOW,
  PIC_HAMMER, PIC_HAMMERGLOW, PIC_HAMMERPUMP, PIC_HAMMERPUMPGLOW, PIC_HAMMERSAW, PIC_HAMMERSAWGLOW,
  PIC_SAWMAG, PIC_SAWMAGGLOW, PIC_SAWHEAT, PIC_SAWHEATGLOW, PIC_SAWZAP, PIC_SAWZAPGLOW,
  PIC_RLARGE, PIC_RSMALL, PIC_RMETER, PIC_RMLEFT, PIC_RMRIGHT, PIC_RANTI, PIC_TAHOMA, PIC_ZAPTIMER, PIC_ZAPX,
  PIC_RAILE, PIC_RAILEGLOW, PIC_RAILS, PIC_RAILSGLOW, PIC_RAILM, PIC_RAILMGLOW, PIC_RAILBOLT, PIC_KNUCKLE, PIC_WHIPLASH,
  PIC_COUNT };
// (the ranks: Devil May Cry 4's words drawn as ULTRAKILL's pictures - tools/draw_ranks.py; its top rank gave way to SSS,
// the owner 2026-10-21 - the 8th the 7th again)
static const char *const _astrPic[PIC_COUNT] = { "StyleRank0", "StyleRank1", "StyleRank2", "StyleRank3", "StyleRank4",
  "StyleRank5", "StyleRank6", "StyleRank6",
  "Icon_Piercer", "Icon_PiercerGlow", "Icon_Marksman", "Icon_MarksmanGlow", "Icon_Feedbacker", "Ring", "Font",
  "Icon_Cannon", "Icon_CannonGlow", "Icon_Shotgun", "Icon_ShotgunGlow", "Icon_Rocket", "Icon_RocketGlow", "Icon_Flamer",
  "Icon_FlamerGlow", "Icon_Sharpshooter", "Icon_SharpshooterGlow", "Icon_Pump",
  "Icon_PumpGlow", "Icon_Saw", "Icon_SawGlow",
  "Icon_AltPiercer", "Icon_AltPiercerGlow", "Icon_AltMarksman", "Icon_AltMarksmanGlow", "Icon_AltSharpshooter",
  "Icon_AltSharpshooterGlow",
  "Icon_NailMagnet", "Icon_NailMagnetGlow", "Icon_NailHeat", "Icon_NailHeatGlow", "Icon_NailZap", "Icon_NailZapGlow",
  "Icon_Hammer", "Icon_HammerGlow", "Icon_HammerPump", "Icon_HammerPumpGlow", "Icon_HammerSaw", "Icon_HammerSawGlow",
  "Icon_SawMagnet", "Icon_SawMagnetGlow", "Icon_SawHeat", "Icon_SawHeatGlow", "Icon_SawZap", "Icon_SawZapGlow",
  "Round_Large", "Round_Small", "Round_Meter", "Round_MeterLeft", "Round_MeterRight", "Round_Anti", "Tahoma",
  "Zap_Timer", "Zap_X",
  "Icon_Railcannon", "Icon_RailcannonGlow", "Icon_RailScrew", "Icon_RailScrewGlow", "Icon_RailMalice",
  "Icon_RailMaliceGlow", "Rail_Bolt", "Icon_Knuckleblaster", "Icon_Whiplash" };
static Pic _apic[PIC_COUNT];

struct Glyph { BOOL bHas; FLOAT x, y, w, h, bx, by, adv; };
static Glyph _ag[128];
static BOOL _bFontRead = FALSE, _bFontOk = FALSE;
static FLOAT _fPoint = 149.0f, _fLine = 145.5f, _fAscent = 131.0f, _fAtlasW = 1024.0f, _fAtlasH = 1024.0f, _fCapMid = 54.0f;

static void ReadPic(INDEX i) {
  Pic &p = _apic[i];
  if (p.bTried) return;
  p.bTried = TRUE;
  p.bOk = tga::Read(_fnmApplicationPath + CTString("Mods\\UltraSam\\Hud\\") + _astrPic[i] + ".tga", p.w, p.h, p.aub);
  p.uGL = 0;
  p.ulGeneration = 0;
};

void Preload(void) {
  for (INDEX i = 0; i < PIC_COUNT; i++) ReadPic(i);
};

static unsigned int PicGL(INDEX i) {
  ReadPic(i);
  Pic &p = _apic[i];
  if (!p.bOk) return 0;
  if (p.uGL == 0 || p.ulGeneration != vmdraw::Generation()) {
    p.uGL = vmdraw::MakeTexture(p.w, p.h, &p.aub[0], false);
    p.ulGeneration = vmdraw::Generation();
  }
  return p.uGL;
};

// (its fonts: 0 the HUD's VCR OSD Mono - Font.txt -, 1 SmileOS's Tahoma 8px - Tahoma.txt, the shop's screens; the one in
// use in the globals above, the other kept here)
struct FontSet { Glyph ag[128]; BOOL bRead, bOk; FLOAT fPoint, fLine, fAscent, fAtlasW, fAtlasH, fCapMid; };
static FontSet _afs[2];
static INDEX _iFontNow = -1, _iWFont = 0;

static void ReadFont(void);
static void UseFont(INDEX i) {
  i = Clamp(i, (INDEX)0, (INDEX)1);
  if (i == _iFontNow) return;
  // (the one in use kept; the asked one read once, then put in use)
  if (_iFontNow >= 0) {
    FontSet &o = _afs[_iFontNow];
    memcpy(o.ag, _ag, sizeof(_ag));
    o.bRead = _bFontRead; o.bOk = _bFontOk; o.fPoint = _fPoint; o.fLine = _fLine; o.fAscent = _fAscent;
    o.fAtlasW = _fAtlasW; o.fAtlasH = _fAtlasH; o.fCapMid = _fCapMid;
  }
  _iFontNow = i;
  FontSet &n = _afs[i];
  if (!n.bRead) {
    memset(_ag, 0, sizeof(_ag));
    _bFontRead = FALSE;
    _bFontOk = FALSE;
    ReadFont();
    return;
  }
  memcpy(_ag, n.ag, sizeof(_ag));
  _bFontRead = n.bRead; _bFontOk = n.bOk; _fPoint = n.fPoint; _fLine = n.fLine; _fAscent = n.fAscent;
  _fAtlasW = n.fAtlasW; _fAtlasH = n.fAtlasH; _fCapMid = n.fCapMid;
};

static void ReadFont(void) {
  if (_iFontNow < 0) _iFontNow = 0;
  if (_bFontRead) return;
  _bFontRead = TRUE;
  FILE *f = fopen((_fnmApplicationPath + (_iFontNow == 1 ? "Mods\\UltraSam\\Hud\\Tahoma.txt" :
    "Mods\\UltraSam\\Hud\\Font.txt")).str_String, "r");
  if (f == NULL) return;
  char achLine[256];
  INDEX ct = 0;
  while (fgets(achLine, sizeof(achLine), f) != NULL) {
    int iCode = 0;
    float x, y, w, h, bx, by, adv;
    if (sscanf(achLine, "face %f %f %f %*f %f %f", &x, &y, &w, &h, &bx) == 5) {
      _fPoint = x; _fLine = y; _fAscent = w; _fAtlasW = h; _fAtlasH = bx;
    } else if (sscanf(achLine, "c %d %f %f %f %f %f %f %f", &iCode, &x, &y, &w, &h, &bx, &by, &adv) == 8 && iCode > 0 &&
      iCode < 128) {
      Glyph &g = _ag[iCode];
      g.bHas = TRUE; g.x = x; g.y = y; g.w = w; g.h = h; g.bx = bx; g.by = by; g.adv = adv;
      ct++;
    }
  }
  fclose(f);
  // (a line of capitals centred on its middle: 'H' its height)
  if (_ag['H'].bHas) _fCapMid = _ag['H'].by - _ag['H'].h * 0.5f;
  _bFontOk = ct > 0;
};

// ---- its canvases, seen by its HUD camera
struct Canvas { FLOAT ox, oy, oz, fYaw, sx, sy, sz; };
static const Canvas GUN = { -1.06f, -0.53f, 1.0f, -30.0f, 0.0007f, 0.001f, 0.001f };
static const Canvas STYLE = { 1.3f, 0.3f, 1.0f, 30.0f, 0.001f, 0.002f, 0.001f };
// a panel on one: its own units from its bottom left (Unity's: up is up), where that is on the canvas (from its
// middle), its scale, its depth
struct Frame { const Canvas *pc; FLOAT x, y, sx, sy, z; };

static float _afProj[16];
static FLOAT _fSqueeze = 1.0f;   // its HUD camera's x scale (narrower than 16:9)
// tests: one frame's every quad into the log - its screen corners in pixels from the bottom left, as tools/ukprobe's
// "ui" gives ULTRAKILL's (the audit, 2026-10-20)
INDEX us_iHudDump = 0;
static BOOL _bDump = FALSE;
static FLOAT _fDumpW = 1.0f, _fDumpH = 1.0f;

// ---- its sway (the owner's eyes on ULTRAKILL - no script of its own moves its HUD: its canvases lag the camera a touch,
// as on a spring - a turn leaves them behind, then they catch up; moving ahead brings them nearer (spread from the
// middle), a jump drops them, a landing shakes them; the crosshair and its arcs stay put). A spring for each: the
// canvases' place (x right, y up, z to the eye; HUD units, the canvases a unit off) and turn (yaw: their front to the
// left; pitch: up), each pulled to the lag the camera's speed asks for, a little past it and back.
static const FLOAT SWAY_HZ = 2.5f;          // its spring's own frequency
static const FLOAT SWAY_DAMP = 0.45f;       // under 1: a little past and back
static const FLOAT SWAY_MOVE = 0.00175f;    // its lag a m/s of the camera's (HUD units; the owner: "half as lively")
static const FLOAT SWAY_MOVE_MAX = 0.06f;
static const FLOAT SWAY_TURN = 0.005f;      // its lag a deg/s of the camera's turn (deg)
static const FLOAT SWAY_TURN_MAX = 2.5f;
static FLOAT _afSway[5] = { 0, 0, 0, 0, 0 }, _afSwayV[5] = { 0, 0, 0, 0, 0 };   // x, y, z, yaw, pitch
static FLOAT _afSwayCos[2] = { 1, 1 }, _afSwaySin[2] = { 0, 0 };
static CPlacement3D _plSwayLast;
static BOOL _bSwayLast = FALSE;
static FLOAT _fSwaySpeed = 0.0f, _fSwayTurnSpeed = 0.0f;
static FLOAT _afSwayRate[5] = { 0, 0, 0, 0, 0 };   // the camera's speeds, smoothed (Sam turns it a tick at a time)
static const FLOAT SWAY_SMOOTH = 0.06f;            // over so long (s)
static ULONG _ctSwayFixed = 0;                     // (its numbers found not numbers and put back at rest: Status)

// ULTRAKILL's own, as its code has it (D-024; the owner, 2026-10-22: "look how it really works"): its NewMovement moves
// its HUD (the canvases' parent, under the HUD camera - which moves too, but its HUD with it: unseen) each frame, unless
// "reduce HUD motion": toward the player's velocity on the camera's own axes / -1000 (its units: the canvases a unit
// off), a 15th of the way a frame-second (MoveTowards by 15 x the distance x dt) - no spring, no turn of its own, no
// bound. Moving ahead brings it nearer (spread from the middle), aside leaves it behind, a jump drops it, a fall lifts it;
// turning in place moves nothing. The owner's tuned one by the eye was the same lag but a spring, and turning too.
static const FLOAT SWAY_UK_PER = 1.0f / 1000.0f;   // its place a unit/s of the player's (code: NewMovement, the /1000f)
static const FLOAT SWAY_UK_RATE = 15.0f;           // its way there a second (code: Time.deltaTime * 15f * distance)

static void SwayUk(CEntity *pen, FLOAT dt) {
  const CPlacement3D pl = aim::Seen(pen, TRUE);
  // (the player's velocity, as its rb.velocity: the rules' while they move him, else Sam's own)
  const FLOAT3D v = movement::Active() ? usmove::Velocity() : ((CMovableEntity *)pen)->en_vCurrentTranslationAbsolute;
  FLOATmatrix3D m;
  MakeRotationMatrixFast(m, pl.pl_OrientationAngle);
  // (on the camera's own axes - x right, y up, z behind - in its units a second)
  const FLOAT3D vView = v * !m / usmove::_settings.fUnit;
  _fSwaySpeed = v.Length();   // (m/s, as its line tells)
  _fSwayTurnSpeed = 0.0f;
  const FLOAT f = Min(dt * SWAY_UK_RATE, 1.0f);
  for (INDEX i = 0; i < 3; i++) {
    FLOAT fTarget = -vView(i + 1) * SWAY_UK_PER * Max(us_fHudSway, 0.0f);
    // (a velocity that isn't a number - the tester's fling in the Sacred Yards' water - would have left its canvases
    // nowhere for good: Finite.h. None taken; the place back at rest if it got one)
    if (!finite::Is(fTarget)) fTarget = 0.0f;
    _afSway[i] += (fTarget - _afSway[i]) * f;
    if (finite::Fix(_afSway[i])) _ctSwayFixed++;
    _afSwayV[i] = 0.0f;
  }
  for (INDEX i = 3; i < 5; i++) _afSway[i] = _afSwayV[i] = 0.0f;
  for (INDEX i = 0; i < 2; i++) {
    _afSwayCos[i] = 1.0f;
    _afSwaySin[i] = 0.0f;
  }
  _bSwayLast = FALSE;
};

static void Sway(CEntity *pen, FLOAT dt) {
  if (us_bHudSwayUk) {
    SwayUk(pen, dt);
    return;
  }
  const CPlacement3D pl = aim::Seen(pen, TRUE);
  FLOAT afTarget[5] = { 0, 0, 0, 0, 0 };
  if (_bSwayLast && dt > 0.0f) {
    const FLOAT3D vMove = pl.pl_PositionVector - _plSwayLast.pl_PositionVector;
    // (a jump in place - a teleport, a save loaded: none)
    if (vMove.Length() < 8.0f) {
      FLOATmatrix3D m;
      MakeRotationMatrixFast(m, pl.pl_OrientationAngle);
      const FLOAT3D vView = (vMove / dt) * !m;   // the camera's speed on its own axes (x right, y up, z behind)
      const FLOAT fTurnH = NormalizeAngle(pl.pl_OrientationAngle(1) - _plSwayLast.pl_OrientationAngle(1)) / dt;
      const FLOAT fTurnP = NormalizeAngle(pl.pl_OrientationAngle(2) - _plSwayLast.pl_OrientationAngle(2)) / dt;
      const FLOAT afRaw[5] = { vView(1), vView(2), vView(3), fTurnH, fTurnP };
      const FLOAT f = Min(dt / SWAY_SMOOTH, 1.0f);
      for (INDEX i = 0; i < 5; i++) _afSwayRate[i] += (afRaw[i] - _afSwayRate[i]) * f;
    }
  }
  const FLOAT *r = _afSwayRate;
  _fSwaySpeed = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
  _fSwayTurnSpeed = sqrtf(r[3] * r[3] + r[4] * r[4]);
  // (held back where the world held them: the camera's way the other way; the faster, the further - within bounds)
  for (INDEX i = 0; i < 3; i++) afTarget[i] = Clamp(-r[i] * SWAY_MOVE * us_fHudSway, -SWAY_MOVE_MAX, SWAY_MOVE_MAX);
  afTarget[3] = Clamp(-r[3] * SWAY_TURN * us_fHudSway, -SWAY_TURN_MAX, SWAY_TURN_MAX);
  afTarget[4] = Clamp(-r[4] * SWAY_TURN * us_fHudSway, -SWAY_TURN_MAX, SWAY_TURN_MAX);
  _plSwayLast = pl;
  _bSwayLast = TRUE;
  if (dt <= 0.0f) return;
  // (the spring, in steps of 1/240 s at most)
  const FLOAT w = 2.0f * 3.14159265f * SWAY_HZ;
  const INDEX ct = Clamp((INDEX)ceilf(dt * 240.0f), (INDEX)1, (INDEX)48);
  const FLOAT h = dt / ct;
  for (INDEX k = 0; k < ct; k++) {
    for (INDEX i = 0; i < 5; i++) {
      const FLOAT a = w * w * (afTarget[i] - _afSway[i]) - 2.0f * SWAY_DAMP * w * _afSwayV[i];
      _afSwayV[i] += a * h;
      _afSway[i] += _afSwayV[i] * h;
    }
  }
  // (Finite.h: nothing kept that isn't a number)
  for (INDEX i = 0; i < 5; i++) {
    BOOL bFixed = finite::Fix(_afSway[i]);
    bFixed |= finite::Fix(_afSwayV[i]);
    bFixed |= finite::Fix(_afSwayRate[i]);
    if (bFixed) _ctSwayFixed++;
  }
  if (us_fHudSway <= 0.0f) {
    for (INDEX i = 0; i < 5; i++) _afSway[i] = _afSwayV[i] = 0.0f;
  }
  for (INDEX i = 0; i < 2; i++) {
    const FLOAT a = _afSway[3 + i] * (3.14159265f / 180.0f);
    _afSwayCos[i] = cosf(a);
    _afSwaySin[i] = sinf(a);
  }
};
static ULONG _ctDrawn = 0;

// Its draws gathered (PERF.md item 16): each letter, each piece of a panel was a GL draw of its own - 144 a frame, 0.165 of
// its 0.21 ms (27.11). Those in a row with the same picture, blend and projection go as one: the same triangles in the
// same order - the same pixels (no depth: each over the ones before, as they were drawn one by one). Gathered only
// between BatchOn and BatchOff (the view's HUD, the end window); a draw outside them goes at once, as it was.
INDEX us_bHudBatch = TRUE;
INDEX us_bTestHudBlack = FALSE;   // tests: the view black under the HUD (its own pixels compared, the world's moving)
static BOOL _bBatching = FALSE;
static std::vector<float> _afBatchPos, _afBatchUV;
static std::vector<UBYTE> _aubBatch;
static std::vector<unsigned int> _auBatchIdx;
static float _afBatchProj[16];
static unsigned int _uBatchTex = 0;
static int _iBatchMode = 0;
static ULONG _ctBatchDraws = 0, _ctBatchPieces = 0;   // (its draws and the pieces in them: Status)

static void BatchFlush(void) {
  if (_auBatchIdx.empty()) return;
  perf::SubScope ss(perf::SUB_HUD_GL);
  vmdraw::Draw(_afBatchProj, _uBatchTex, &_afBatchPos[0], &_afBatchUV[0], &_aubBatch[0], (int)(_afBatchPos.size() / 3),
    &_auBatchIdx[0], (int)_auBatchIdx.size(), _iBatchMode);
  _ctBatchDraws++;
  _afBatchPos.clear();
  _afBatchUV.clear();
  _aubBatch.clear();
  _auBatchIdx.clear();
};

static void BatchOn(void) { _bBatching = us_bHudBatch != 0; };
static void BatchOff(void) {
  BatchFlush();
  _bBatching = FALSE;
};

// (its GL draws timed: Perf's "hud's GL")
static void HudDraw(const float *afProj, unsigned int uTex, const float *afPos, const float *afUV, const UBYTE *aub,
  int ctVerts, const unsigned int *auIdx, int ctIdx, int iMode) {
  if (!_bBatching) {
    perf::SubScope ss(perf::SUB_HUD_GL);
    vmdraw::Draw(afProj, uTex, afPos, afUV, aub, ctVerts, auIdx, ctIdx, iMode);
    return;
  }
  if (!_auBatchIdx.empty() && (uTex != _uBatchTex || iMode != _iBatchMode ||
    memcmp(afProj, _afBatchProj, sizeof(_afBatchProj)) != 0)) {
    BatchFlush();
  }
  if (_auBatchIdx.empty()) {
    memcpy(_afBatchProj, afProj, sizeof(_afBatchProj));
    _uBatchTex = uTex;
    _iBatchMode = iMode;
  }
  const unsigned int uBase = (unsigned int)(_afBatchPos.size() / 3);
  _afBatchPos.insert(_afBatchPos.end(), afPos, afPos + ctVerts * 3);
  _afBatchUV.insert(_afBatchUV.end(), afUV, afUV + ctVerts * 2);
  _aubBatch.insert(_aubBatch.end(), aub, aub + ctVerts * 4);
  for (int i = 0; i < ctIdx; i++) _auBatchIdx.push_back(uBase + auIdx[i]);
  _ctBatchPieces++;
};

static void ToView(const Frame &fr, FLOAT px, FLOAT py, float *pv) {
  // (a frame on the screen itself - no canvas: the screen's pixels from its bottom left, under the crosshair's ortho)
  if (fr.pc == NULL) {
    pv[0] = fr.x + px * fr.sx;
    pv[1] = fr.y + py * fr.sy;
    pv[2] = 0.0f;
    return;
  }
  const Canvas &c = *fr.pc;
  const FLOAT cx = (fr.x + px * fr.sx) * c.sx, cy = (fr.y + py * fr.sy) * c.sy, cz = fr.z * c.sz;
  const FLOAT a = c.fYaw * (3.14159265f / 180.0f);
  // (Unity's turn about the up axis; its camera looks along +z, GL's along -z)
  const FLOAT x = cx * cosf(a) + cz * sinf(a), z = -cx * sinf(a) + cz * cosf(a);
  FLOAT vx = x + c.ox, vy = cy + c.oy, vz = -(z + c.oz);
  // its sway: turned round the eye (yaw, then pitch), moved
  const FLOAT x1 = vx * _afSwayCos[0] + vz * _afSwaySin[0], z1 = -vx * _afSwaySin[0] + vz * _afSwayCos[0];
  const FLOAT y2 = vy * _afSwayCos[1] - z1 * _afSwaySin[1], z2 = vy * _afSwaySin[1] + z1 * _afSwayCos[1];
  vx = x1 + _afSway[0];
  vy = y2 + _afSway[1];
  vz = z2 + _afSway[2];
  pv[0] = vx * _fSqueeze;
  pv[1] = vy;
  pv[2] = vz;
};

static void Quad(const Frame &fr, FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, COLOR col, unsigned int uTex = 0,
  FLOAT u0 = 0.0f, FLOAT v0 = 0.0f, FLOAT u1 = 1.0f, FLOAT v1 = 1.0f) {
  if (x1 <= x0 || y1 <= y0 || (col & 0xFF) == 0) return;
  float afPos[12];
  ToView(fr, x0, y0, afPos + 0);
  ToView(fr, x1, y0, afPos + 3);
  ToView(fr, x0, y1, afPos + 6);
  ToView(fr, x1, y1, afPos + 9);
  // (the picture's rows from its top: v0 the top)
  const float afUV[8] = { u0, v1, u1, v1, u0, v0, u1, v0 };
  const UBYTE r = (UBYTE)(col >> 24), g = (UBYTE)(col >> 16), b = (UBYTE)(col >> 8), al = (UBYTE)col;
  const UBYTE aub[16] = { r, g, b, al,  r, g, b, al,  r, g, b, al,  r, g, b, al };
  const unsigned int auIdx[6] = { 0, 1, 2, 2, 1, 3 };
  HudDraw(_afProj, uTex, afPos, afUV, aub, 4, auIdx, 6, 4);
  if (_bDump) {
    // (its corners through the HUD camera: bottom left, top left, top right, bottom right - the probe's order)
    static const INDEX aiOrder[4] = { 0, 2, 3, 1 };
    CTString strCorners = "";
    for (INDEX k = 0; k < 4; k++) {
      const float *v = afPos + aiOrder[k] * 3;
      const float *P = _afProj;
      const FLOAT cx = P[0] * v[0] + P[4] * v[1] + P[8] * v[2] + P[12];
      const FLOAT cy = P[1] * v[0] + P[5] * v[1] + P[9] * v[2] + P[13];
      const FLOAT cw = P[3] * v[0] + P[7] * v[1] + P[11] * v[2] + P[15];
      strCorners += CTString(0, " %.1f,%.1f", (cx / cw * 0.5f + 0.5f) * _fDumpW, (cy / cw * 0.5f + 0.5f) * _fDumpH);
    }
    US_LOG(SB_TAG " hud quad: %s %.1f %.1f %.1f %.1f | corners%s | colour %.3f %.3f %.3f %.3f | tex %u\n",
      fr.pc == &GUN ? "gun" : fr.pc == NULL ? "screen" : "style", x0, y0, x1, y1, strCorners.str_String, r / 255.0f,
      g / 255.0f, b / 255.0f,
      al / 255.0f, uTex);
  }
};

// A panel or a bar as ULTRAKILL's Image of type Sliced: its sprite's corners kept (fBorder of its pixels, x 1 / 5.4 -
// its pixelsPerUnitMultiplier - in the panel's own units; shrunk as Unity's when the rect is smaller), its middle
// stretched - their corners cut at 45 degrees (Round_*: the audit, 2026-10-20 - ours were sharp rectangles)
static const FLOAT SLICE_MULT = 5.4f;
static void Slice(const Frame &fr, FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, COLOR col, INDEX iPic, FLOAT fBorder) {
  const unsigned int uTex = PicGL(iPic);
  if (uTex == 0 || _apic[iPic].w <= 0) {
    Quad(fr, x0, y0, x1, y1, col);
    return;
  }
  const FLOAT fUV = fBorder / (FLOAT)_apic[iPic].w;
  FLOAT bx = fBorder / SLICE_MULT, by = bx;
  if (x1 - x0 < 2.0f * bx) bx = (x1 - x0) * 0.5f;
  if (y1 - y0 < 2.0f * by) by = (y1 - y0) * 0.5f;
  const FLOAT ax[4] = { x0, x0 + bx, x1 - bx, x1 }, ay[4] = { y0, y0 + by, y1 - by, y1 };
  const FLOAT au[4] = { 0.0f, fUV, 1.0f - fUV, 1.0f };
  // (v from the picture's top: the bottom row's 1 - fUV .. 1)
  const FLOAT av[4] = { 1.0f, 1.0f - fUV, fUV, 0.0f };
  for (INDEX j = 0; j < 3; j++) {
    for (INDEX i = 0; i < 3; i++) {
      Quad(fr, ax[i], ay[j], ax[i + 1], ay[j + 1], col, uTex, au[i], av[j + 1], au[i + 1], av[j]);
    }
  }
};

// (fSpacing: TextMeshPro's characterSpacing - an em's share added after each letter but the last)
static FLOAT TextWidth(const char *str, FLOAT fSize, FLOAT fSpacing = 0.0f) {
  const FLOAT k = fSize / _fPoint;
  FLOAT w = 0.0f;
  INDEX ct = 0;
  for (const char *pch = str; *pch != 0; pch++) {
    const INDEX i = (UBYTE)*pch;
    if (i < 128 && _ag[i].bHas) {
      w += _ag[i].adv * k;
      ct++;
    }
  }
  return w + (ct > 1 ? (ct - 1) * fSpacing * fSize : 0.0f);
};

// A line of text: x its left (iAlign 0), middle (1) or right (2); y its capitals' middle, or (bBaseline) its baseline.
static void Text(const Frame &fr, const char *str, FLOAT x, FLOAT y, FLOAT fSize, INDEX iAlign, COLOR col,
  BOOL bBaseline = FALSE, FLOAT fSpacing = 0.0f) {
  UseFont(0);
  ReadFont();
  if (!_bFontOk) return;
  const unsigned int uFont = PicGL(PIC_FONT);
  if (uFont == 0) return;
  const FLOAT k = fSize / _fPoint;
  const FLOAT fWidth = TextWidth(str, fSize, fSpacing);
  FLOAT fPen = x - (iAlign == 1 ? fWidth * 0.5f : iAlign == 2 ? fWidth : 0.0f);
  const FLOAT fBase = bBaseline ? y : y - _fCapMid * k;
  const FLOAT PAD = 2.0f;   // atlas pixels around a glyph (its soft edge)
  for (const char *pch = str; *pch != 0; pch++) {
    const INDEX i = (UBYTE)*pch;
    if (i >= 128 || !_ag[i].bHas) continue;
    const Glyph &g = _ag[i];
    if (g.w > 0.0f && g.h > 0.0f) {
      const FLOAT l = fPen + (g.bx - PAD) * k, t = fBase + (g.by + PAD) * k;
      const FLOAT r = l + (g.w + 2.0f * PAD) * k, b = t - (g.h + 2.0f * PAD) * k;
      Quad(fr, l, b, r, t, col, uFont, (g.x - PAD) / _fAtlasW, (g.y - PAD) / _fAtlasH, (g.x + g.w + PAD) / _fAtlasW,
        (g.y + g.h + PAD) / _fAtlasH);
    }
    fPen += g.adv * k + fSpacing * fSize;
  }
};

static COLOR Times(COLOR col, FLOAT f) {
  const UBYTE r = (UBYTE)Clamp((col >> 24) * f, 0.0f, 255.0f), g = (UBYTE)Clamp(((col >> 16) & 0xFF) * f, 0.0f, 255.0f);
  const UBYTE b = (UBYTE)Clamp(((col >> 8) & 0xFF) * f, 0.0f, 255.0f);
  return (r << 24) | (g << 16) | (b << 8) | (col & 0xFF);
};

static COLOR Alpha(COLOR col, FLOAT a) { return (col & 0xFFFFFF00) | (UBYTE)Clamp(a * 255.0f, 0.0f, 255.0f); };

// ---- what it shows, eased as its bars do
static FLOAT _fHp = 0.0f, _fHpAfter = 0.0f, _fAnti = 0.0f, _fStamina = 0.0f;
static FLOAT _afStaminaFlash[3] = { 0, 0, 0 };
static BOOL _abStaminaFull[3] = { TRUE, TRUE, TRUE };
static BOOL _bStaminaIntro = FALSE;   // (its StaminaMeter just come on: its intro - from none, faster)
static DOUBLE _tmLast = -1.0;   // (as drawn - gametime::Drawn)
static INDEX _iSamInfo = -1;   // Sam's hud_bShowInfo as we found it (-1: not touched)
static FLOAT _fSamCrosshair = -1.0f;   // his hud_fCrosshairOpacity as we found it (-1: not touched)

// Sam's crosshair not drawn while ours is on (CPlayerWeapons::RenderCrosshair patched): his opacity can't hide it - he
// holds it at 0.1 and up each frame (PlayerWeapons.es: Clamp(hud_fCrosshairOpacity, 0.1, 1)), and ours at 0 left his
// faint over ours (the tester, 2026-11-04: "Sam's crosshair a little but seen"). The opacity's 0 only if the patch fails.
typedef void (CEntity::*CRenderCrosshair)(CProjection3D &, CDrawPort *, CPlacement3D &);
static CRenderCrosshair _pRenderCrosshair = NULL;
static BOOL _bCrosshairHooked = FALSE;
static ULONG _ctSamCrosshairs = 0;   // his crosshair's draws skipped

class CCrosshairHook : public CEntity {
public:
  void P_RenderCrosshair(CProjection3D &pr, CDrawPort *pdp, CPlacement3D &plView) {
    if (us_bHud) {
      _ctSamCrosshairs++;
      return;
    }
    (this->*_pRenderCrosshair)(pr, pdp, plView);
  };
};

void Init(void) {
  StructPtr ptr(ClassicsCore_GetEntitiesSymbol(game::SYM_RENDER_CROSSHAIR));
  if (ptr.iAddress == NULL) {
    CPrintF(SB_TAG " (CPlayerWeapons::RenderCrosshair isn't in the Entities library: Sam's crosshair faint under ours)\n");
    return;
  }
  _pRenderCrosshair = ptr(CRenderCrosshair());
  HFuncPatch hPatch = CreatePatch(_pRenderCrosshair, &CCrosshairHook::P_RenderCrosshair,
    "UltraSam: CPlayerWeapons::RenderCrosshair()");
  _bCrosshairHooked = hPatch != NULL && hPatch->IsPatched();
};
// the crosshair HUD's arcs: what they show (their fills), each group's fade (its FadeOutBars: 2 s from a change, its
// alpha that, at most 1)
static FLOAT _afArcLast[2][4];
static FLOAT _afArcFade[2] = { 0, 0 };

static FLOAT Toward(FLOAT f, FLOAT fTo, FLOAT fStep) { return f < fTo ? Min(f + fStep, fTo) : Max(f - fStep, fTo); };

static void Ease(CEntity *pen, FLOAT dt) {
  const FLOAT fHealth = ((CLiveEntity *)pen)->en_fHealth;
  // (its HealthBar: up eased, down at once; the after-image down eased; the hard damage eased)
  if (_fHp < fHealth) _fHp = Toward(_fHp, fHealth, dt * ((fHealth - _fHp) * 5.0f + 5.0f));
  else _fHp = fHealth;
  if (_fHpAfter < _fHp) _fHpAfter = _fHp;
  else _fHpAfter = Toward(_fHpAfter, _fHp, dt * ((_fHpAfter - _fHp) * 5.0f + 5.0f));
  const FLOAT fAnti = damage::HardDamage();
  _fAnti = Toward(_fAnti, fAnti, dt * (Abs(_fAnti - fAnti) * 5.0f + 5.0f));
  // (its StaminaMeter: 25 + 25 x the gap a second; just come on - V1 activated, the HUD booting - its intro from none:
  // 10 + 5 x the gap, its three bars full 0.08, 0.22 and 1.0 s on, as the probe heard their sounds)
  const FLOAT fSt = usmove::Stamina() * 100.0f;
  if (_bStaminaIntro) {
    _fStamina = Toward(_fStamina, fSt, dt * ((fSt - _fStamina) * 5.0f + 10.0f));
    if (_fStamina >= fSt) _bStaminaIntro = FALSE;
  } else {
    _fStamina = Toward(_fStamina, fSt, dt * (Abs(fSt - _fStamina) * 25.0f + 25.0f));
  }
  // (the crosshair's arcs: a change - seen 2 s, fading out over the last; the hard damage's not till it's gone)
  const FLOAT afHealth[4] = { _fHp, _fHpAfter, _fAnti, 0.0f }, afStamina[4] = { _fStamina, 0.0f, 0.0f, 0.0f };
  for (INDEX g = 0; g < 2; g++) {
    const FLOAT *af = g == 0 ? afHealth : afStamina;
    BOOL bChanged = FALSE;
    for (INDEX k = 0; k < 4; k++) {
      if (Abs(af[k] - _afArcLast[g][k]) > 0.01f) bChanged = TRUE;
      _afArcLast[g][k] = af[k];
    }
    if (bChanged || (g == 0 && _fAnti > 0.01f)) _afArcFade[g] = 2.0f;
    else _afArcFade[g] = Max(_afArcFade[g] - dt, 0.0f);
  }
  for (INDEX i = 0; i < 3; i++) {
    const BOOL bFull = _fStamina >= (i + 1) * 100.0f - 0.01f;
    // (a charge full: its flash and its sound - the StaminaMeter's, BatteryCharged at 1.5, 1.6, 1.7 by the charge)
    if (bFull && !_abStaminaFull[i]) {
      _afStaminaFlash[i] = 1.0f;
      feel::PlayAt(feel::SND_STAMINACHARGED, 1.0f, 1.5f + 0.1f * i);
    }
    _abStaminaFull[i] = bFull;
    _afStaminaFlash[i] = Max(_afStaminaFlash[i] - dt, 0.0f);
  }
};

// ---- its panels opening (HudOpenEffect on the gun's, the stats' and the speedometer's: as the HUD comes - a level's
// start - each from a scale of 0.05 across to its 4, then up: each way at (its gap + 0.1) x 30 a second, real time;
// about 0.12 s a way - read by tools/ukprobe, 2026-10-20)
static BOOL _bOpenDue = TRUE;
static DOUBLE _tOpen = -1.0;
static void BossBarsReset(void);
static void BootReset(void);
void Open(void) {
  _bOpenDue = TRUE;
  // (a new world: all of it on - unless the tube's fall turns it off till V1's activated, TubeFall.h)
  BootReset();
  // (a new world: no bar from the last one's boss)
  BossBarsReset();
};

// ---- off till V1's activated, then on piece by piece (ULTRAKILL's PlayerActivatorRelay: its toActivate one each 0.2 s,
// its delay - read from its first room's prefab: the stats panel, its health, its stamina, the gun's panel, the
// railcannon's, the gun's icon, the crosshair, the speedometer; each panel opening as it comes on - TubeFall.h)
enum { BOOT_STATS, BOOT_HEALTH, BOOT_STAMINA, BOOT_GUNPANEL, BOOT_RAIL, BOOT_GUNICON, BOOT_CROSSHAIR, BOOT_SPEED,
  BOOT_COUNT };
static const FLOAT BOOT_STEP = 0.2f;   // (its Invoke's: game time - a pause holds it)
static BOOL _bOff = FALSE;
static DOUBLE _tBoot = -1.0;           // the game time it began (-1: none - all of it on)
static DOUBLE _atOn[BOOT_COUNT];       // the real time each piece came on (its panel opens from then, unscaled - as its own)
void SetOff(BOOL bOff) { _bOff = bOff; };
static void BootReset(void) { _tBoot = -1.0; };
void Boot(void) {
  _bOff = FALSE;
  _tBoot = gametime::Drawn();
  for (INDEX i = 0; i < BOOT_COUNT; i++) _atOn[i] = -1.0;
};
// (a piece just come on: its own sound - ULTRAKILL's sources on its pieces, heard by the probe at its Sandbox's start
// 2026-11-26: the stats panel's and the gun's UI Startup, the health's and the stamina's dark-ui power on, the
// crosshair's BeepBeep; its health's and stamina's bars from none - their HealthBar's and StaminaMeter's first frames)
static void BootOn(INDEX iStep) {
  static const char *const astrPiece[BOOT_COUNT] = { "the stats panel", "its health", "its stamina", "the gun's panel",
    "the railcannon's", "the gun's icon", "the crosshair", "the speedometer" };
  US_LOG(SB_TAG " hud: %s on, %.2f s after V1's activation\n", astrPiece[iStep], (FLOAT)(gametime::Drawn() - _tBoot));
  switch (iStep) {
    case BOOT_STATS: case BOOT_GUNPANEL: feel::Play(feel::SND_HUDSTARTUP); break;
    case BOOT_HEALTH:
      feel::Play(feel::Has(feel::SND_HUDPOWER2) ? feel::SND_HUDPOWER2 : feel::SND_HUDPOWER1);
      _fHp = _fHpAfter = 0.0f;
      break;
    case BOOT_STAMINA:
      feel::Play(feel::SND_HUDPOWER1);
      _fStamina = 0.0f;
      for (INDEX i = 0; i < 3; i++) _abStaminaFull[i] = FALSE;
      _bStaminaIntro = TRUE;
      break;
    case BOOT_CROSSHAIR: feel::Play(feel::SND_HUDBEEP); break;
  }
};

static BOOL Booted(INDEX iStep) {
  if (_tBoot < 0.0) return TRUE;
  const DOUBLE tm = gametime::Drawn();
  // (the game's time back before it - another game: all on)
  if (tm < _tBoot) {
    _tBoot = -1.0;
    return TRUE;
  }
  if (tm - _tBoot < iStep * BOOT_STEP) return FALSE;
  if (_atOn[iStep] < 0.0) {
    _atOn[iStep] = realtime::Now();
    BootOn(iStep);
  }
  return TRUE;
};
// (a panel's opening: from its world's first frame - or from when it came on, booting; Booted asked first)
static DOUBLE OpenedAt(INDEX iStep) { return _tBoot < 0.0 || _atOn[iStep] < 0.0 ? _tOpen : Max(_tOpen, _atOn[iStep]); };

// (its scale this frame: x, y - 4 when open; its gap u from 4 eases as (u0 + 0.1) e^(-30 t) - 0.1 till it's none)
static void OpenScale(DOUBLE tFrom, FLOAT &fX, FLOAT &fY) {
  fX = fY = 4.0f;
  if (tFrom < 0.0) return;
  const FLOAT t = (FLOAT)(realtime::Now() - tFrom);
  const FLOAT u0 = 4.0f - 0.05f, tWay = logf((u0 + 0.1f) / 0.1f) / 30.0f;
  if (t >= 2.0f * tWay || t < 0.0f) return;
  if (t < tWay) {
    fX = 4.0f - ((u0 + 0.1f) * expf(-30.0f * t) - 0.1f);
    fY = 0.05f;
  } else {
    fY = 4.0f - ((u0 + 0.1f) * expf(-30.0f * (t - tWay)) - 0.1f);
  }
};

// The stats panel's health (its Panel (2) and its sliders: the after-image, the hard damage from the right, the health,
// over 100)
static void DrawHealth(const Frame &st) {
  Slice(st, 5, 23, 195, 41, 0x00000080, PIC_RSMALL, 25.0f);
  const FLOAT y0 = 22.1f, y1 = 41.9f, x0 = 5.0f, w = 190.0f;
  Slice(st, x0, y0, x0 + w, y1, 0x000000B0, PIC_RMETER, 31.0f);
  Slice(st, x0, y0, x0 + w * Clamp(_fHpAfter / 100.0f, 0.0f, 1.0f), y1, HP_AFTER, PIC_RSMALL, 25.0f);
  if (_fAnti > 0.0f) Slice(st, x0 + w * (1.0f - Clamp(_fAnti / 100.0f, 0.0f, 1.0f)) - 2.0f, y0, x0 + w + 2.0f, y1, HP_ANTI,
    PIC_RANTI, 25.0f);
  Slice(st, x0, y0, x0 + w * Clamp(_fHp / 100.0f, 0.0f, 1.0f), y1, HP, PIC_RSMALL, 25.0f);
  if (_fHpAfter > 100.0f) Slice(st, x0, y0, x0 + w * Clamp((_fHpAfter - 100.0f) / 100.0f, 0.0f, 1.0f), y1, HP_AFTER,
    PIC_RSMALL, 25.0f);
  if (_fHp > 100.0f) Slice(st, x0, y0, x0 + w * Clamp((_fHp - 100.0f) / 100.0f, 0.0f, 1.0f), y1, HP_OVER, PIC_RSMALL, 25.0f);
  Text(st, "+", 15.0f, 32.0f, 17.1f, 1, 0xFFFFFFFF);
  // (white always: the stats panel's HealthBar (Filler) leaves its HP Text's colour be - changeTextColor 0, its normal
  // colour not white; red at 30 is the other HUDs' big number. Red here sank into the red bar - the tester, 2026-11-04)
  Text(st, CTString(0, "%.0f", _fHp).str_String, 20.0f, 32.0f, 17.05f, 0, 0xFFFFFFFF);
};

// ...its stamina: three bars of 100 (Panel (3))
static void DrawStamina(const Frame &st) {
  Slice(st, 5, 5, 195, 21, 0x0000007D, PIC_RSMALL, 25.0f);
  static const FLOAT axL[3] = { 5.0f, 69.0f, 134.0f }, axR[3] = { 66.0f, 131.0f, 195.0f };
  // (the first bar's left end cut to a point, the last's right; the middle one square - its sprite none)
  static const INDEX aiBar[3] = { PIC_RMLEFT, -1, PIC_RMRIGHT };
  for (INDEX i = 0; i < 3; i++) {
    const FLOAT f = Clamp((_fStamina - i * 100.0f) / 100.0f, 0.0f, 1.0f);
    const COLOR col = _abStaminaFull[i] ? STAMINA : i == 0 ? STAMINA_EMPTY : STAMINA_CHARGING;
    if (aiBar[i] < 0) {
      Quad(st, axL[i], 5.0f, axR[i], 21.0f, 0x000000B0);
      Quad(st, axL[i], 4.2f, axL[i] + (axR[i] - axL[i]) * f, 21.8f, col);
      if (_afStaminaFlash[i] > 0.0f) Quad(st, axL[i], 4.2f, axR[i], 21.8f, Alpha(0xFFFFFFFF, _afStaminaFlash[i]));
      continue;
    }
    Slice(st, axL[i], 5.0f, axR[i], 21.0f, 0x000000B0, aiBar[i], 25.0f);
    Slice(st, axL[i], 4.2f, axL[i] + (axR[i] - axL[i]) * f, 21.8f, col, aiBar[i], 25.0f);
    if (_afStaminaFlash[i] > 0.0f) Slice(st, axL[i], 4.2f, axR[i], 21.8f, Alpha(0xFFFFFFFF, _afStaminaFlash[i]), aiBar[i],
      25.0f);
  }
};

// The stats panel and the gun's (GunCanvas) - its pieces as they've come on (Booted)
static void DrawGunCanvas(void) {
  // (nothing of it before its stats panel)
  if (!Booted(BOOT_STATS)) return;
  // StatsPanel: at the canvas's bottom left, -79 across, 200 x 46, x4, 45 deep
  FLOAT fOpenX, fOpenY;
  OpenScale(OpenedAt(BOOT_STATS), fOpenX, fOpenY);
  const Frame st = { &GUN, -441.0f - 79.0f, -248.0f, fOpenX, fOpenY, 45.0f };
  Slice(st, 0, 0, 200, 46, 0x0000007D, PIC_RLARGE, 37.0f);
  if (Booted(BOOT_HEALTH)) DrawHealth(st);
  if (Booted(BOOT_STAMINA)) DrawStamina(st);
  // the arm: its icon filled by its punches (2), dimmer below one (its FistPanel; the arm's own icon and colour - the
  // Feedbacker blue, the Knuckleblaster red)
  Slice(st, 201, 0, 247, 46, 0x00000080, PIC_RLARGE, 37.0f);
  const BOOL bKnuckle = fist::us_iArm == 1;
  const unsigned int uArm = PicGL(bKnuckle ? PIC_KNUCKLE : PIC_FEEDBACKER);
  const COLOR colArm = VARIANT[bKnuckle ? 2 : 0];
  Quad(st, 206, 5, 242, 41, uArm != 0 ? Times(colArm, 0.2f) : 0x000000FF, uArm);
  const FLOAT fPunches = fist::PunchStamina();
  const FLOAT fFill = Clamp(fPunches / 2.0f, 0.0f, 1.0f);
  if (uArm != 0) Quad(st, 206, 5, 242, 5 + 36 * fFill, fPunches >= 1.0f ? colArm : Times(colArm, 0.6f), uArm, 0.0f,
    1.0f - fFill, 1.0f, 1.0f);
  // the railcannon's charge (its RailcannonChargePanel, over the arm's: 46 x 100, its right edge 47 past the stats panel's,
  // its middle 73.75 over the panel's) while one's owned: its bolt filled from below in red by the charge / 4, black under
  // it; full, all of it blue - flashing white from full, back at 1 a second
  {
    static FLOAT fFlash = 0.0f;
    static DOUBLE tmWas = -1.0;
    static BOOL bFlashed = FALSE;
    const DOUBLE tmNow = gametime::Drawn();
    const FLOAT dt = tmWas < 0.0 || tmNow < tmWas ? 0.0f : Min((FLOAT)(tmNow - tmWas), 0.1f);
    tmWas = tmNow;
    const FLOAT fCharge = rail::Charge();
    if (fCharge > 4.0f) {
      if (!bFlashed) fFlash = 1.0f;
      bFlashed = TRUE;
      fFlash = Max(fFlash - dt, 0.0f);
    } else {
      fFlash = 0.0f;
      bFlashed = FALSE;
    }
    if (Booted(BOOT_RAIL) && weapons::HasRail(player::Local())) {
      Slice(st, 201, 46.75f, 247, 146.75f, 0x00000080, PIC_RLARGE, 37.0f);
      const unsigned int uBolt = PicGL(PIC_RAILBOLT);
      if (uBolt != 0 && fCharge > 4.0f) {
        const COLOR colFull = 0x40E7FFFF;
        const UBYTE ubF = (UBYTE)(fFlash * 255.0f);
        const COLOR col = fFlash > 0.0f ? RGBAToColor(64 + (255 - 64) * ubF / 255, 231 + (255 - 231) * ubF / 255, 255, 255) :
          colFull;
        Quad(st, 206, 51.75f, 242, 141.75f, col, uBolt);
      } else if (uBolt != 0) {
        const FLOAT f = Clamp(fCharge / 4.0f, 0.0f, 1.0f);
        Quad(st, 206, 51.75f, 242, 141.75f, 0x000000AD, uBolt);
        Quad(st, 206, 51.75f, 242, 51.75f + 90.0f * f, 0xFF0000FF, uBolt, 0.0f, 1.0f - f, 1.0f, 1.0f);
      }
    }
  }
  // GunPanel: above it, 187 up, 200 x 100 - the gun's icon and its glow in the variant's colour (the Piercer blue, the
  // Marksman green; the cannon - ours, D-031 - green: its rocket launcher's cannonball variant's; the shotgun's Core Eject
  // blue - its WeaponDescriptor's Shotgun and ShotgunGlow, its variation 0)
  const INDEX iGun = weapons::InHand();
  // the icon's glow: its Animator's clip GunGlow (2 s, its state at speed 0.2 - 10 s a round), from 0 again as a gun's
  // drawn: up to full over 5 s and back, eased 3x^2 - 2x^3 (sampled by tools/ukprobe "clip", 2026-10-20; was a steady 0.75)
  static INDEX iGunWas = -1;
  static DOUBLE tmGlowStart = 0.0;
  const DOUBLE tmGlowNow = gametime::Drawn();
  if (iGun != iGunWas || tmGlowNow < tmGlowStart) tmGlowStart = tmGlowNow;
  iGunWas = iGun;
  const FLOAT fGlowRound = fmodf((FLOAT)((tmGlowNow - tmGlowStart) / 10.0), 1.0f);
  const FLOAT fGlowX = fGlowRound < 0.5f ? fGlowRound * 2.0f : 2.0f - fGlowRound * 2.0f;
  const FLOAT fGlow = fGlowX * fGlowX * (3.0f - 2.0f * fGlowX);
  if (iGun >= 1 && iGun <= 21 && Booted(BOOT_GUNPANEL)) {
    FLOAT fGunX, fGunY;
    OpenScale(OpenedAt(BOOT_GUNPANEL), fGunX, fGunY);
    const Frame gp = { &GUN, -441.0f - 79.0f, -248.0f + 187.0f, fGunX, fGunY, 45.0f };
    Slice(gp, 0, 0, 200, 100, 0x0000007D, PIC_RLARGE, 37.0f);
    // (slot 4 - D-033: the rocket launcher Freezeframe's blue, the cannon S.R.S.'s green, the flamethrower Firestarter's red;
    // their icons ours - tools/draw_slot4_icons.py)
    // (the Sharpshooter: its own, red - its descriptor's RevolverSharp, variation 2)
    // (Pump Charge: its descriptor's Shotgun1, green - variation 1)
    // (the nailguns: the Attractor blue, the Overheat green, the JumpStart red)
    // (the railcannons: the Electric blue, the Screwdriver green, the Malicious red)
    const COLOR col = VARIANT[iGun >= 19 ? iGun - 19 : iGun >= 16 ? iGun - 16 : iGun >= 13 ? iGun - 13 : iGun >= 10 ? iGun - 10 : iGun == 3 || iGun == 8 ? 1 : iGun == 4 || iGun == 5 ? 0 :
      iGun == 6 || iGun == 7 || iGun == 9 ? 2 : iGun - 1];
    // (an alternative revolver: its own icon)
    const BOOL bAlt = weapons::InHandAlt();
    const unsigned int uIcon = bAlt ? PicGL(iGun == 1 ? PIC_APIERCER : iGun == 2 ? PIC_AMARKSMAN : PIC_ASHARP) :
      PicGL(iGun == 1 ? PIC_PIERCER : iGun == 2 ? PIC_MARKSMAN : iGun == 4 ? PIC_SHOTGUN :
      iGun == 5 ? PIC_ROCKET : iGun == 6 ? PIC_FLAMER : iGun == 7 ? PIC_SHARP : iGun == 8 ? PIC_PUMP : iGun == 9 ? PIC_SAW :
      iGun == 10 ? PIC_NAILMAG : iGun == 11 ? PIC_NAILHEAT : iGun == 12 ? PIC_NAILZAP : iGun == 13 ? PIC_HAMMER :
      iGun == 14 ? PIC_HAMMERPUMP : iGun == 15 ? PIC_HAMMERSAW : iGun == 16 ? PIC_SAWMAG : iGun == 17 ? PIC_SAWHEAT :
      iGun == 18 ? PIC_SAWZAP : iGun == 19 ? PIC_RAILE : iGun == 20 ? PIC_RAILS : iGun == 21 ? PIC_RAILM : PIC_CANNON);
    const unsigned int uGlow = bAlt ? PicGL(iGun == 1 ? PIC_APIERCERGLOW : iGun == 2 ? PIC_AMARKSMANGLOW : PIC_ASHARPGLOW) :
      PicGL(iGun == 1 ? PIC_PIERCERGLOW : iGun == 2 ? PIC_MARKSMANGLOW : iGun == 4 ? PIC_SHOTGUNGLOW :
      iGun == 5 ? PIC_ROCKETGLOW : iGun == 6 ? PIC_FLAMERGLOW : iGun == 7 ? PIC_SHARPGLOW : iGun == 8 ? PIC_PUMPGLOW :
      iGun == 9 ? PIC_SAWGLOW : iGun == 10 ? PIC_NAILMAGGLOW : iGun == 11 ? PIC_NAILHEATGLOW : iGun == 12 ? PIC_NAILZAPGLOW :
      iGun == 13 ? PIC_HAMMERGLOW : iGun == 14 ? PIC_HAMMERPUMPGLOW : iGun == 15 ? PIC_HAMMERSAWGLOW : iGun == 16 ? PIC_SAWMAGGLOW :
      iGun == 17 ? PIC_SAWHEATGLOW : iGun == 18 ? PIC_SAWZAPGLOW : iGun == 19 ? PIC_RAILEGLOW : iGun == 20 ? PIC_RAILSGLOW :
      iGun == 21 ? PIC_RAILMGLOW : PIC_CANNONGLOW);
    // (its icon on after the panel - its Filler/Image, booting; the speedometer after the icon)
    if (!Booted(BOOT_GUNICON)) return;
    if (iGun == 3 || iGun == 5 || iGun == 6) {
      // (the cannon: its ball's charge - dim, filled from below as it comes back, as the arm's; its glow once it's ready;
      // the rocket launcher: its freeze's time the same way - its timerMeter)
      // (the flamethrower: its gasoline's fuel)
      const FLOAT f = Clamp(iGun == 3 ? cannon::Ready() : iGun == 5 ? rockets::FreezeLeft() / 5.0f : gasoline::Fuel(), 0.0f, 1.0f);
      if (uIcon != 0) {
        Quad(gp, 5, 5, 195, 95, Times(col, 0.4f), uIcon);   // (empty: dim but seen - at 0.2 the owner saw no icon)
        Quad(gp, 5, 5, 195, 5 + 90 * f, f >= 1.0f ? col : Times(col, 0.6f), uIcon, 0.0f, 1.0f - f, 1.0f, 1.0f);
      }
      if (uGlow != 0 && f >= 1.0f) Quad(gp, 5, 5, 195, 95, Alpha(col, fGlow), uGlow);
    } else {
      if (uIcon != 0) Quad(gp, 5, 5, 195, 95, col, uIcon);
      if (uGlow != 0) Quad(gp, 5, 5, 195, 95, Alpha(col, fGlow), uGlow);
    }
  }
  // SpeedometerPanel: on top of the gun's (590 up, its 587 + 3), 200 x 25, x4 - "SPEED: 12.34 hu/s", white, 16 pt in
  // its middle; its number new every 0.064 s (Speedometer.FixedUpdate); its kind us_iSpeedType
  if (us_bShowSpeed && movement::Active() && Booted(BOOT_SPEED)) {
    static CTString strSpeed = "";
    static DOUBLE tLast = -1.0;
    const DOUBLE tNow = realtime::Now();
    if (tLast < 0.0 || tNow - tLast > 0.064 || tNow < tLast) {
      // (ULTRAKILL's Speedometer: its GetPlayerVelocity(trueVelocity) - the rocket's he rides added - whole, along the
      // plane across his gravity, or along it. Ours had his body's alone - on a rocket 0 - and the rules' own speed along
      // the floor)
      const FLOAT3D v = usmove::PlayerVelocity(TRUE) / usmove::_settings.fUnit;
      CEntity *penMe = player::Local();
      const FLOAT3D vDown = penMe != NULL ? ((CMovableEntity *)penMe)->en_vGravityDir : FLOAT3D(0, -1, 0);
      const FLOAT fVert = Abs(v % vDown);
      if (us_iSpeedType == 1) strSpeed.PrintF("SPEED: %.2f u/s", v.Length());
      else if (us_iSpeedType == 3) strSpeed.PrintF("SPEED: %.2f vu/s", fVert);
      else strSpeed.PrintF("SPEED: %.2f hu/s", (v - vDown * (v % vDown)).Length());
      tLast = tNow;
    }
    FLOAT fSpX, fSpY;
    OpenScale(OpenedAt(BOOT_SPEED), fSpX, fSpY);
    const Frame sp = { &GUN, -441.0f - 79.0f, -248.0f + 590.0f, fSpX, fSpY, 45.0f };
    Slice(sp, 0, 0, 200, 25, 0x0000007D, PIC_RLARGE, 37.0f);
    Text(sp, strSpeed.str_String, 100.0f, 12.5f, 16.0f, 1, 0xFFFFFFFF);
  }
};

// The style meter (StyleCanvas: its Panel (1), 442 x 496 in the canvas's middle)
static void DrawStyleCanvas(void) {
  style::View v;
  style::GetView(v);
  if (!v.bCombo) return;
  // (its Panel (1) 45 deep on the canvas, as the gun's panels - no picture of its own; its panels' and bars' corners cut
  // as theirs: the audit, 2026-10-20 - ours was 0 deep, under a dark panel of its own)
  const Frame sc = { &STYLE, -221.0f, -248.0f, 1.0f, 1.0f, 45.0f };
  // the rank's picture (Panel (2), the top 150; a pop as points come, a shake as the player's hurt)
  Slice(sc, 0, 346, 442, 496, 0x00000080, PIC_RLARGE, 37.0f);
  const unsigned int uRank = PicGL(PIC_RANK0 + Clamp(v.iRank, (INDEX)0, (INDEX)6));
  if (uRank != 0) {
    FLOAT cx = 221.0f, cy = 421.0f;
    if (v.fShake > 0.0f) {
      cx += v.fShake * (rand() % 7 - 3);
      cy += v.fShake * (rand() % 7 - 3);
    }
    const FLOAT hw = 221.0f * v.fScale, hh = 75.0f * v.fScale;
    Quad(sc, cx - hw, cy - hh, cx + hw, cy + hh, 0xFFFFFFFF, uRank);
  }
  // its meter (Slider: its bar 25 high, 5.5 under the rank's panel)
  Slice(sc, 0, 315.5f, 442, 340.5f, 0x000000FF, PIC_RLARGE, 37.0f);
  Slice(sc, 0, 315.5f, 442 * v.fFill, 340.5f, 0xFFFFFFFF, PIC_RLARGE, 37.0f);
  // the feed (Panel: 5..311; its text from the top, the newest first)
  Slice(sc, 0, 5, 442, 311, 0x00000080, PIC_RLARGE, 37.0f);
  const FLOAT fLine = _fLine * 48.0f / _fPoint, fFirst = 311.0f - _fAscent * 48.0f / _fPoint;
  // (its styleInfo: left - ULTRAKILL's text starts at the panel's edge, ours was centred: the audit, 2026-10-20)
  for (INDEX i = 0; i < v.ctFeed && i < 5; i++) {
    // (a name wider than the panel - ours, "+ RETURN TO SENDER": smaller to fit in it, the owner saw it run out)
    const FLOAT fW = TextWidth(v.astrFeed[i].str_String, 48.0f);
    const FLOAT fSize = fW > 436.0f ? 48.0f * 436.0f / fW : 48.0f;
    Text(sc, v.astrFeed[i].str_String, 2.0f, fFirst - i * fLine, fSize, 0, v.acolFeed[i], TRUE);
  }
  // the multiplier (bottom right) and its name (bottom left) - its StyleCalculator: shown from leaving the ground till
  // it's back to 1; "x1.23" white, from 2 orange and bigger (60) shaking 3, at 3 red (72) shaking 6
  const BOOL bAirborne = !usmove::Ground() || usmove::Sliding();
  if (bAirborne || v.fAir > 1.0f) {
    const BOOL bMax = v.fAir >= 3.0f, bHigh = v.fAir >= 2.0f;
    const FLOAT fShake = bMax ? 6.0f : bHigh ? 3.0f : 0.0f;
    const FLOAT dx = fShake > 0.0f ? (FLOAT)(rand() % (INDEX)(2 * fShake)) - fShake : 0.0f;
    const FLOAT dy = fShake > 0.0f ? (FLOAT)(rand() % (INDEX)(2 * fShake)) - fShake : 0.0f;
    Text(sc, CTString(0, "x%.2f", v.fAir).str_String, 437.0f + dx, 12.0f + dy, bMax ? 72.0f : bHigh ? 60.0f : 48.0f, 2,
      bMax ? 0xFF0000FF : bHigh ? 0xFFA500FF : 0xFFFFFFFF, TRUE);
    Text(sc, "MULTIPLIER", 6.0f + dx, 12.0f + dy, 35.0f, 0, 0xFFFFFFFF, TRUE);
  }
  // the gun's freshness (its four sliders across the same 442 x 40 under the meter, each filled over its own part of
  // 0..10 - DULL 0..1, STALE 1..5, USED 5..7.5, FRESH 7.5..10 - the higher on top; its state's text, 40)
  if (v.bFresh) {
    static const FLOAT afFrom[4] = { 0.0f, 1.0f, 5.0f, 7.5f }, afTo[4] = { 1.0f, 5.0f, 7.5f, 10.0f };
    static const COLOR acol[4] = { 0x1F1111FF, 0x4D3E3EFF, 0xFF0000FF, 0xFFB900FF };
    for (INDEX i = 0; i < 4; i++) {
      const FLOAT f = Clamp((v.fFresh - afFrom[i]) / (afTo[i] - afFrom[i]), 0.0f, 1.0f);
      Slice(sc, 0, -40, 442 * f, 0, acol[i], PIC_RLARGE, 37.0f);
    }
    Text(sc, v.strFresh, 221.0f, -20.0f, 40.0f, 1, 0xFFFFFFFF);
  }
};

// ---- the crosshair (its Crosshair: a 5 px dot and four 2 x 6.5 strokes 5.8 off, white) and its HUD (crossHairHud 2: the
// ring circlemedium, 32 across, filled round - the health on the left from the bottom up (its after-image red under it,
// the hard damage grey from the top down), the stamina on the right in three of 54 deg from the bottom up), on a canvas
// of 1280 x 720 scaled to the screen (its CanvasScaler: the width's and the height's scale halfway)
static void Arc(FLOAT cx, FLOAT cy, FLOAT r, FLOAT fFrom, FLOAT fSweep, COLOR col, unsigned int uRing) {
  // (a fan from the middle, the ring's picture over the square: angles in degrees, 0 to the right, round to the left)
  if (Abs(fSweep) < 0.1f || (col & 0xFF) == 0) return;
  const INDEX ct = Clamp((INDEX)(Abs(fSweep) / 6.0f) + 1, (INDEX)2, (INDEX)64);
  float afPos[(64 + 2) * 3], afUV[(64 + 2) * 2];
  UBYTE aub[(64 + 2) * 4];
  unsigned int auIdx[64 * 3];
  afPos[0] = cx; afPos[1] = cy; afPos[2] = 0; afUV[0] = 0.5f; afUV[1] = 0.5f;
  for (INDEX i = 0; i <= ct; i++) {
    const FLOAT a = (fFrom + fSweep * i / ct) * (3.14159265f / 180.0f);
    // (out to the square's edge, its corners too)
    const FLOAT dx = cosf(a), dy = sinf(a), m = 1.0f / Max(Abs(dx), Abs(dy));
    afPos[(i + 1) * 3] = cx + dx * m * r;
    afPos[(i + 1) * 3 + 1] = cy + dy * m * r;
    afPos[(i + 1) * 3 + 2] = 0;
    afUV[(i + 1) * 2] = 0.5f + dx * m * 0.5f;
    afUV[(i + 1) * 2 + 1] = 0.5f - dy * m * 0.5f;
  }
  for (INDEX i = 0; i <= ct + 1; i++) {
    aub[i * 4] = (UBYTE)(col >> 24); aub[i * 4 + 1] = (UBYTE)(col >> 16); aub[i * 4 + 2] = (UBYTE)(col >> 8); aub[i * 4 + 3] = (UBYTE)col;
  }
  for (INDEX i = 0; i < ct; i++) { auIdx[i * 3] = 0; auIdx[i * 3 + 1] = i + 1; auIdx[i * 3 + 2] = i + 2; }
  HudDraw(_afProj, uRing, afPos, afUV, aub, ct + 2, auIdx, ct * 3, 4);
};

static void Rect2D(FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, COLOR col) {
  const float afPos[12] = { x0, y0, 0,  x1, y0, 0,  x0, y1, 0,  x1, y1, 0 };
  const float afUV[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
  const UBYTE r = (UBYTE)(col >> 24), g = (UBYTE)(col >> 16), b = (UBYTE)(col >> 8), al = (UBYTE)col;
  const UBYTE aub[16] = { r, g, b, al,  r, g, b, al,  r, g, b, al,  r, g, b, al };
  const unsigned int auIdx[6] = { 0, 1, 2, 2, 1, 3 };
  HudDraw(_afProj, 0, afPos, afUV, aub, 4, auIdx, 6, 4);
};

// A line of text on the screen (its pixels from the bottom left - after the crosshair's ortho): x its middle, y its
// capitals' middle, fSize in pixels
static void ScreenText(const char *str, FLOAT x, FLOAT y, FLOAT fSize, COLOR col) {
  UseFont(0);
  ReadFont();
  if (!_bFontOk) return;
  const unsigned int uFont = PicGL(PIC_FONT);
  if (uFont == 0 || (col & 0xFF) == 0) return;
  const FLOAT k = fSize / _fPoint;
  FLOAT fPen = x - TextWidth(str, fSize) * 0.5f;
  const FLOAT fBase = y - _fCapMid * k;
  const FLOAT PAD = 2.0f;
  const UBYTE r = (UBYTE)(col >> 24), g = (UBYTE)(col >> 16), b = (UBYTE)(col >> 8), al = (UBYTE)col;
  const UBYTE aub[16] = { r, g, b, al,  r, g, b, al,  r, g, b, al,  r, g, b, al };
  const unsigned int auIdx[6] = { 0, 1, 2, 2, 1, 3 };
  for (const char *pch = str; *pch != 0; pch++) {
    const INDEX i = (UBYTE)*pch;
    if (i >= 128 || !_ag[i].bHas) continue;
    const Glyph &gl = _ag[i];
    if (gl.w > 0.0f && gl.h > 0.0f) {
      const FLOAT l = fPen + (gl.bx - PAD) * k, t = fBase + (gl.by + PAD) * k;
      const FLOAT rr = l + (gl.w + 2.0f * PAD) * k, bb = t - (gl.h + 2.0f * PAD) * k;
      const float afPos[12] = { l, bb, 0,  rr, bb, 0,  l, t, 0,  rr, t, 0 };
      const FLOAT u0 = (gl.x - PAD) / _fAtlasW, v0 = (gl.y - PAD) / _fAtlasH;
      const FLOAT u1 = (gl.x + gl.w + PAD) / _fAtlasW, v1 = (gl.y + gl.h + PAD) / _fAtlasH;
      const float afUV[8] = { u0, v1, u1, v1, u0, v0, u1, v0 };
      HudDraw(_afProj, uFont, afPos, afUV, aub, 4, auIdx, 6, 4);
    }
    fPen += gl.adv * k;
  }
};

// The level's name at its start (LevelName.h - its Level Name Popup: on its screen canvas, 1280 x 720 scaled by the
// screen - its CanvasScaler's ScaleWithScreenSize, match 0.5 - its top line 26 at 245 over the middle, its name 46 at
// 210; white by its alpha)
static void DrawLevelName(FLOAT w, FLOAT h) {
  levelname::View v;
  levelname::GetView(v);
  if (v.fAlpha <= 0.0f) return;
  const FLOAT k = sqrtf((w / 1280.0f) * (h / 720.0f));
  const COLOR col = Alpha(0xFFFFFFFF, v.fAlpha);
  if (v.strLayer != "") ScreenText(v.strLayer.str_String, w * 0.5f, h * 0.5f + 245.0f * k, 26.0f * k, col);
  if (v.strName != "") ScreenText(v.strName.str_String, w * 0.5f, h * 0.5f + 210.0f * k, 46.0f * k, col);
};

// The damage on the screen (DamageDebug.h): its lines at the top left - away from the crosshair, the guns, the style
// meter - left-aligned, the newest first under the series' sum
static INDEX BossBarRows(void);
static void DrawDamageDebug(FLOAT w, FLOAT h) {
  dmgdebug::Line al[8];
  const INDEX ct = dmgdebug::Lines(al, 8);
  if (ct <= 0) return;
  const FLOAT k = sqrtf((w / 1280.0f) * (h / 720.0f));
  const FLOAT fSize = 18.0f * k, fLine = 24.0f * k, fLeft = 24.0f * k;
  // (under the boss bars while they're up - over them, the owner's shot)
  const FLOAT fTop = h - (40.0f + BossBarRows() * 57.0f) * k;
  for (INDEX i = 0; i < ct; i++) {
    const FLOAT fW = TextWidth(al[i].str.str_String, fSize);
    ScreenText(al[i].str.str_String, fLeft + fW * 0.5f, fTop - i * fLine, fSize, Alpha(al[i].col, al[i].fAlpha));
  }
};

// A mark in the hit journal (HitLog.h): "MARK n" at the top, under where the level's name goes - 2 s, then fading
static void DrawHitMark(FLOAT w, FLOAT h) {
  CTString str;
  FLOAT fAlpha;
  if (!hitlog::Toast(str, fAlpha)) return;
  const FLOAT k = sqrtf((w / 1280.0f) * (h / 720.0f));
  ScreenText(str.str_String, w * 0.5f, h - 140.0f * k, 30.0f * k, Alpha(0xFFD040FF, fAlpha));
};

static void DrawCrosshair(FLOAT w, FLOAT h) {
  // (the screen's pixels, from its bottom left)
  const float afOrtho[16] = { 2.0f / w, 0, 0, 0,  0, 2.0f / h, 0, 0,  0, 0, -1, 0,  -1, -1, 0, 1 };
  memcpy(_afProj, afOrtho, sizeof(_afProj));
  const FLOAT k = sqrtf((w / 1280.0f) * (h / 720.0f));
  const FLOAT cx = floorf(w * 0.5f), cy = floorf(h * 0.5f);
  // (its small plus as it shows: a bar 8 x 2 across, one 2 x 8 up, a square 4 x 4 in the middle - pixels at 1080p,
  // 1.5 of the canvas's; edges on whole pixels. The owner, 2026-10-20: "make the crosshair as small" - ours was 28 px)
  const FLOAT a = 2.6667f * k, b = 0.6667f * k, c = 1.3333f * k;
  #define PX(v) floorf((v) + 0.5f)
  Rect2D(PX(cx - a), PX(cy - b), PX(cx + a), PX(cy + b), 0xFFFFFFFF);
  Rect2D(PX(cx - b), PX(cy - a), PX(cx + b), PX(cy + a), 0xFFFFFFFF);
  Rect2D(PX(cx - c), PX(cy - c), PX(cx + c), PX(cy + c), 0xFFFFFFFF);
  #undef PX
  const unsigned int uRing = PicGL(PIC_RING);
  if (uRing == 0) return;
  const FLOAT r = 16.0f * k, MAX = 0.485f * 360.0f;
  // the health (left: from the bottom, round to the right - clockwise, 3 deg past it)
  const FLOAT aH = Min(_afArcFade[0], 1.0f);
  if (aH > 0.0f) {
    Arc(cx, cy, r, -93.0f, -MAX * Clamp(_fHpAfter / 100.0f, 0.0f, 1.0f), Alpha(0xFF0000FF, aH), uRing);
    Arc(cx, cy, r, -93.0f, -MAX * Clamp(_fHp / 100.0f, 0.0f, 1.0f), Alpha(0x44FF45FF, aH), uRing);
    if (_fHp > 100.0f) Arc(cx, cy, r, -93.0f, -MAX * Clamp((_fHp - 100.0f) / 100.0f, 0.0f, 1.0f), Alpha(0xB3FFB3FF, aH), uRing);
    Arc(cx, cy, r, 93.0f, MAX * Clamp(_fAnti / 100.0f, 0.0f, 1.0f), Alpha(0xBFBFBFFF, aH), uRing);
  }
  // the stamina (right: three of 54 deg from the bottom up, each its bar's colour)
  const FLOAT aS = Min(_afArcFade[1], 1.0f);
  if (aS > 0.0f) {
    static const FLOAT afFrom[3] = { -87.0f, -27.4f, 31.9f };
    for (INDEX i = 0; i < 3; i++) {
      const FLOAT f = Clamp((_fStamina - i * 100.0f) / 100.0f, 0.0f, 1.0f);
      const COLOR col = _abStaminaFull[i] ? STAMINA : i == 0 ? STAMINA_EMPTY : STAMINA_CHARGING;
      Arc(cx, cy, r, afFrom[i], 54.0f * f, Alpha(col, aS * ((col & 0xFF) / 255.0f)), uRing);
    }
  }
  // Dual Wield's meter (its PowerUpBar - 55 u across at 0.82 on the crosshair's canvas: 22.5 u round), filled from the
  // top round to the left by its juice's share, in the power-up's colour (1, 0.6, 0)
  const FLOAT fJuice = dualwield::Juice01();
  if (fJuice > 0.0f) Arc(cx, cy, 22.5f * k, 90.0f, 360.0f * fJuice, 0xFF9900FF, uRing);
};

// Dual Wield's vignette (its PowerUpMeter's: the screen's edges in the power-up's colour, by the juice's share - a
// post-process of its; ours soft bands from the edges in)
static void DrawVignette(FLOAT w, FLOAT h) {
  const FLOAT fJuice = dualwield::Juice01();
  if (fJuice <= 0.0f) return;
  const float afOrtho[16] = { 2.0f / w, 0, 0, 0,  0, 2.0f / h, 0, 0,  0, 0, -1, 0,  -1, -1, 0, 1 };
  memcpy(_afProj, afOrtho, sizeof(_afProj));
  const FLOAT d = 0.2f * h;
  const float afPos[8 * 3] = { 0, 0, 0,  w, 0, 0,  w, h, 0,  0, h, 0,  d, d, 0,  w - d, d, 0,  w - d, h - d, 0,  d, h - d, 0 };
  const float afUV[8 * 2] = { 0 };
  const UBYTE a = (UBYTE)Clamp(0.35f * fJuice * 255.0f, 0.0f, 255.0f);
  const UBYTE aub[8 * 4] = { 255, 153, 0, a,  255, 153, 0, a,  255, 153, 0, a,  255, 153, 0, a,
    255, 153, 0, 0,  255, 153, 0, 0,  255, 153, 0, 0,  255, 153, 0, 0 };
  const unsigned int auIdx[24] = { 0, 1, 4,  4, 1, 5,  1, 2, 5,  5, 2, 6,  2, 3, 6,  6, 3, 7,  3, 0, 7,  7, 0, 4 };
  HudDraw(_afProj, 0, afPos, afUV, aub, 8, auIdx, 24, 4);
};

// ---- the boss's bar (its BossBarManager and BossHealthBarTemplate, at the top of its 1280 x 720 screen canvas: a panel
// 40 in from the sides and 10 down, 56 high - Round_FillLarge, black 0.39 - round a bar 40.6 high 10 further in -
// Round_FillLarge black 0.69 under, Round_FillSmall over: its after-image orange (1, 0.62, 0), its health red -, the name
// over it in capitals (white, 28.4, letters 0.04 em closer); a second bar 1 under the first). Its life a frame, as there:
// the bar filling from nothing as it comes (3x the gap a second), on a hit the after-image waiting 0.15 s and then
// catching up (5x the gap + 0.5 a second), the bar shaken 5 a point of the hit (at most 10, easing out 10 a second), a
// heal green fading back in 0.5 s, the bar there 3 s after its boss. Who the boss is: Sam's say (his HUD's, Music.h);
// its name Netricsa's; its points ULTRAKILL's (Sam's health / us_fDamageScale). Sam's wave fight's counter - his same
// bar - in a second one: its enemies left.
INDEX us_bBossBar = TRUE;
INDEX us_iBossBarTest = 0;

static const ULONG PROP_MAX_HEALTH = (310UL << 8) | 143;   // CEnemyBase.m_fMaxHealth
static const ULONG PROP_BEAST_TYPE = (336UL << 8) | 1;     // CBeast.m_bcType: 0 common, 1 Highlander, 2 his Bride
static const COLOR BOSS_HP = 0xFF0000FF, BOSS_AFTER = 0xFF9D00FF, BOSS_HEAL = 0x00FF00FF;

struct BossBar {
  ULONG ulID;        // whose (0: none)
  CTString strName;
  FLOAT fMax, fShown, fAfter, fCharge, fWait, fShake, fHeal, fGone;
  // (its last hit, for the status: its points, its shake, the time since, the after-image's catching up (-1 not yet))
  FLOAT fHit, fHitShake, tHit, tCaught;
};
enum { BAR_BOSS = 0, BAR_COUNTER, BAR_COUNT };
static BossBar _abb[BAR_COUNT];

// Netricsa's title of an entry (its line after SUBJECT), "" none
static CTString NetricsaTitle(const CTString &strFile) {
  CTString strTitle = "";
  try {
    CTFileStream strm;
    strm.Open_t(CTFileName(strFile));
    BOOL bNext = FALSE;
    while (!strm.AtEOF()) {
      CTString strLine;
      strm.GetLine_t(strLine);
      strLine.TrimSpacesLeft();
      strLine.TrimSpacesRight();
      // (its lines end in \r\n)
      while (strLine.Length() > 0 && (UBYTE)strLine.str_String[strLine.Length() - 1] <= ' ') {
        strLine.TrimRight(strLine.Length() - 1);
      }
      if (bNext) {
        strTitle = strLine;
        break;
      }
      if (strLine == "SUBJECT") bNext = TRUE;
    }
    strm.Close();
  } catch (char *strError) {
    (void)strError;
  }
  return strTitle;
};

// A boss's name as the bar shows it: Netricsa's entry for its kind (DataMP's, then Data's: "Kukulkan, The Wind God"),
// else its own name in the level; in capitals, her accents as plain letters (ULTRAKILL's font is ASCII)
static CTString BossName(CEntity *pen) {
  const CTString strClass = pen->GetClass()->ec_pdecDLLClass->dec_strName;
  CTString strEntry = strClass;
  if (strClass == "Beast") {
    const INDEX iType = player::PropIndex(pen, PROP_BEAST_TYPE, 0);
    strEntry = iType == 2 ? "BeastBiggest" : iType == 1 ? "BeastBig" : "BeastNormal";
  } else if (strClass == "Elemental") {
    strEntry = "ElementalLava";
  }
  CTString strName = NetricsaTitle(CTString("DataMP\\Messages\\Enemies\\") + strEntry + ".txt");
  if (strName == "") strName = NetricsaTitle(CTString("Data\\Messages\\Enemies\\") + strEntry + ".txt");
  if (strName == "") strName = pen->GetName();
  if (strName == "") strName = strClass;
  for (char *pch = strName.str_String; *pch != 0; pch++) {
    const UBYTE c = (UBYTE)*pch;
    char chOut = (char)c;
    if ((c >= 0xC0 && c <= 0xC5) || (c >= 0xE0 && c <= 0xE5)) chOut = 'A';
    else if (c == 0xC7 || c == 0xE7) chOut = 'C';
    else if ((c >= 0xC8 && c <= 0xCB) || (c >= 0xE8 && c <= 0xEB)) chOut = 'E';
    else if ((c >= 0xCC && c <= 0xCF) || (c >= 0xEC && c <= 0xEF)) chOut = 'I';
    else if (c == 0xD1 || c == 0xF1) chOut = 'N';
    else if ((c >= 0xD2 && c <= 0xD6) || (c >= 0xF2 && c <= 0xF6)) chOut = 'O';
    else if ((c >= 0xD9 && c <= 0xDC) || (c >= 0xF9 && c <= 0xFC)) chOut = 'U';
    else if (c >= 0x80) chOut = '?';
    else if (c >= 'a' && c <= 'z') chOut = (char)(c - 'a' + 'A');
    *pch = chOut;
  }
  return strName;
};

// One bar's frame: its points now (fHp), its source there or gone
static void BossBarStep(BossBar &bb, FLOAT fHp, BOOL bThere, FLOAT dt) {
  if (bThere) {
    bb.fGone = 0.0f;
  } else {
    bb.fGone += dt;
    fHp = 0.0f;
  }
  if (bb.fShown != fHp) {
    if (bb.fCharge < fHp) {
      // (coming: all of it filling from nothing)
      bb.fCharge = Toward(bb.fCharge, fHp, (fHp - bb.fCharge) * dt * 3.0f);
      bb.fShown = bb.fCharge;
    } else {
      if (bb.fShown < fHp) bb.fHeal = 0.0f;
      bb.fShake = Max(5.0f * (bb.fShown - fHp), 0.0f);
      if (bb.fShown > fHp) {
        bb.fHit = bb.fShown - fHp;
        bb.fHitShake = Min(bb.fShake, 10.0f);
        bb.tHit = 0.0f;
        bb.tCaught = -1.0f;
      }
      bb.fShown = fHp;
      bb.fWait = 0.15f;
    }
  }
  bb.tHit += dt;
  if (bb.tCaught < 0.0f && bb.fAfter == bb.fShown && bb.fHit > 0.0f) bb.tCaught = bb.tHit;
  if (bb.fAfter != bb.fShown) {
    if (bb.fWait > 0.0f && bb.fShown > 0.0f) {
      bb.fWait = Toward(bb.fWait, 0.0f, dt);
    } else if (bb.fAfter > bb.fShown) {
      bb.fAfter = Toward(bb.fAfter, bb.fShown, dt * (Abs(bb.fAfter - bb.fShown) * 5.0f + 0.5f));
    } else {
      bb.fAfter = bb.fShown;
    }
  }
  bb.fHeal = Toward(bb.fHeal, 1.0f, dt * 2.0f);
  bb.fShake = Toward(Min(bb.fShake, 10.0f), 0.0f, dt * 10.0f);
  if (bb.fGone > 3.0f) bb.ulID = 0;
};

static void BossBarsReset(void) {
  for (INDEX i = 0; i < BAR_COUNT; i++) _abb[i].ulID = 0;
};

static INDEX BossBarRows(void) {
  INDEX ct = 0;
  for (INDEX i = 0; i < BAR_COUNT; i++) ct += us_bBossBar && _abb[i].ulID != 0 && _abb[i].fMax > 0.0f ? 1 : 0;
  return ct;
};

static void BossBarStart(BossBar &bb, ULONG ulID, const CTString &strName, FLOAT fMax) {
  bb.ulID = ulID;
  bb.strName = strName;
  bb.fMax = fMax;
  bb.fShown = bb.fAfter = bb.fCharge = bb.fWait = bb.fShake = bb.fGone = 0.0f;
  bb.fHit = bb.fHitShake = bb.tHit = 0.0f;
  bb.tCaught = -1.0f;
  bb.fHeal = 1.0f;
  US_LOG(SB_TAG " boss bar: %s, %.1f points\n", strName.str_String, fMax);
};

static void BossBarsStep(FLOAT dt) {
  // the boss (or a test's)
  CEntity *pen = us_iBossBarTest != 0 ? physics::FindEntity((ULONG)us_iBossBarTest) : music::Boss();
  if (pen != NULL && (!(pen->GetFlags() & ENF_ALIVE) || (pen->GetFlags() & ENF_DELETED))) pen = NULL;
  BossBar &bb = _abb[BAR_BOSS];
  if (pen != NULL && pen->en_ulID != bb.ulID) {
    const FLOAT fMax = player::PropFloat(pen, PROP_MAX_HEALTH, -1.0f);
    const FLOAT fSamMax = fMax > 0.0f ? fMax : ((CLiveEntity *)pen)->en_fHealth;
    // (a twin of ULTRAKILL's: its points - Bosses.h)
    BossBarStart(bb, pen->en_ulID, BossName(pen), fSamMax / bosses::Scale(pen));
  }
  if (bb.ulID != 0) {
    const BOOL bThere = pen != NULL && pen->en_ulID == bb.ulID;
    BossBarStep(bb, bThere ? ((CLiveEntity *)pen)->en_fHealth / bosses::Scale(pen) : 0.0f, bThere, dt);
  }
  // Sam's wave fight's counter (a kill a point)
  INDEX ctLeft = 0, ctFrom = 0;
  const BOOL bCounter = music::Counter(ctLeft, ctFrom);
  BossBar &bc = _abb[BAR_COUNTER];
  if (bCounter && bc.ulID == 0) BossBarStart(bc, 1, "ENEMIES LEFT", (FLOAT)ctFrom);
  if (bc.ulID != 0) {
    if (bCounter) bc.strName = CTString(0, "ENEMIES LEFT: %d", ctLeft);
    BossBarStep(bc, bCounter ? (FLOAT)ctLeft : 0.0f, bCounter, dt);
  }
};

// (for the status line: each bar's name, points shown of all, its after-image)
static CTString BossBarsStatus(void) {
  CTString str = "";
  for (INDEX i = 0; i < BAR_COUNT; i++) {
    const BossBar &bb = _abb[i];
    if (bb.ulID == 0) continue;
    str += CTString(0, "; boss bar \"%s\" %.2f of %.2f (after-image %.2f, shake %.2f; last hit %.2f, shake %.2f, "
      "after-image caught up in %.2f s)", bb.strName.str_String, bb.fShown, bb.fMax, bb.fAfter, bb.fShake, bb.fHit,
      bb.fHitShake, bb.tCaught);
  }
  return str != "" ? str : CTString("; boss bar none");
};

static void DrawBossBars(FLOAT w, FLOAT h) {
  const float afOrtho[16] = { 2.0f / w, 0, 0, 0,  0, 2.0f / h, 0, 0,  0, 0, -1, 0,  -1, -1, 0, 1 };
  memcpy(_afProj, afOrtho, sizeof(_afProj));
  const FLOAT k = sqrtf((w / 1280.0f) * (h / 720.0f));
  // (its canvas units on the screen: as wide as the screen over k)
  const Frame fr = { NULL, 0.0f, 0.0f, k, k, 0.0f };
  const FLOAT W = w / k, H = h / k;
  INDEX iRow = 0;
  for (INDEX i = 0; i < BAR_COUNT; i++) {
    const BossBar &bb = _abb[i];
    if (bb.ulID == 0 || bb.fMax <= 0.0f) continue;
    const FLOAT fTop = H - 10.0f - iRow * 57.0f;
    iRow++;
    Slice(fr, 40.0f, fTop - 56.0f, W - 40.0f, fTop, 0x00000064, PIC_RLARGE, 37.0f);
    // (the bar and its name shaken together - its Filler)
    const FLOAT sx = bb.fShake > 0.0f ? ((FLOAT)rand() / RAND_MAX * 2.0f - 1.0f) * bb.fShake : 0.0f;
    const FLOAT sy = bb.fShake > 0.0f ? ((FLOAT)rand() / RAND_MAX * 2.0f - 1.0f) * bb.fShake : 0.0f;
    const FLOAT x0 = 50.0f + sx, x1 = W - 50.0f + sx, yc = fTop - 28.0f + sy;
    Slice(fr, x0, yc - 20.3f, x1, yc + 20.3f, 0x000000AF, PIC_RLARGE, 37.0f);
    Slice(fr, x0, yc - 20.3f, x0 + (x1 - x0) * Clamp(bb.fAfter / bb.fMax, 0.0f, 1.0f), yc + 20.3f, BOSS_AFTER,
      PIC_RSMALL, 25.0f);
    Slice(fr, x0, yc - 20.3f, x0 + (x1 - x0) * Clamp(bb.fShown / bb.fMax, 0.0f, 1.0f), yc + 20.3f,
      LerpColor(BOSS_HEAL, BOSS_HP, bb.fHeal), PIC_RSMALL, 25.0f);
    Text(fr, bb.strName.str_String, W * 0.5f + sx, yc + 0.4f, 28.4f, 1, 0xFFFFFFFF, FALSE, -0.04f);
  }
};

// (Sam's own, by address: their names looked up every frame cost 20 us each - ShellVar.h)
static ShellVar<INDEX> _svShowInfo("hud_bShowInfo");
static ShellVar<FLOAT> _svCrosshair("hud_fCrosshairOpacity");
static ShellVar<CTString> _svIntro("sam_strIntroLevel");
static BOOL _bDrawnNow = FALSE;   // drawn in this view (DrawLate's: after the gun)
static ULONG _ctEndDrawn = 0;     // frames the level's end window drawn (DrawEndWindow)

// its HUD camera: 90 deg high, near 0.05, far 10 (column-major); narrower than 16:9 - squeezed across
static void HudCamera(const int *aiVp) {
  const FLOAT fAspect = aiVp[3] > 0 ? (FLOAT)aiVp[2] / (FLOAT)aiVp[3] : 1.778f;
  _fSqueeze = Min(fAspect / 1.778f, 1.0f);
  const FLOAT fN = 0.05f, fF = 10.0f;
  const float afP[16] = { 1.0f / fAspect, 0, 0, 0,  0, 1.0f, 0, 0,  0, 0, (fF + fN) / (fN - fF), -1,
    0, 0, 2.0f * fF * fN / (fN - fF), 0 };
  memcpy(_afProj, afP, sizeof(_afProj));
};

void OnRenderView(CDrawPort *pdp) {
  _bDrawnNow = FALSE;
  CEntity *pen = player::Local();
  // Sam's own HUD hidden while ours is on (as it was when ours goes)
  if (us_bHud) {
    if (_iSamInfo < 0) _iSamInfo = _svShowInfo.Get(0);
    if (_svShowInfo.Get(0) != 0) _pShell->SetINDEX("hud_bShowInfo", 0);
    // (and his crosshair: ours in its place - not drawn, P_RenderCrosshair; its opacity to 0 only with no patch)
    if (!_bCrosshairHooked) {
      if (_fSamCrosshair < 0.0f) _fSamCrosshair = _svCrosshair.Get(0.0f);
      if (_svCrosshair.Get(0.0f) != 0.0f) _pShell->SetFLOAT("hud_fCrosshairOpacity", 0.0f);
    }
  } else {
    Shutdown();
  }
  if (!us_bHud || pdp == NULL || pen == NULL || !(pen->GetFlags() & ENF_ALIVE) || death::Showing()) return;
  // (none under the game's menu - the pause's: its buttons over it, the owner's shot)
  if (GetGameAPI()->IsMenuOn()) return;
  // (none over Sam's intro before his menu - a game of its own on sam_strIntroLevel, its player a camera's - nor over a
  // demo played: their players aren't ours)
  if (_pNetwork->IsPlayingDemo()) return;
  CWorld *pwo = IWorld::GetWorld();
  const CTString *pstrIntro = _svIntro.Ptr();
  if (pwo != NULL && pstrIntro != NULL && pwo->wo_fnmFileName == CTFileName(*pstrIntro)) return;
  if (!vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL) return;
  // (V1 not activated yet - the tube's fall: none of it; its panels open from when it comes on)
  if (_bOff) return;
  const DOUBLE tmNow = gametime::Drawn();
  const FLOAT dt = _tmLast < 0.0 || tmNow < _tmLast ? 0.0f : Min((FLOAT)(tmNow - _tmLast), 0.1f);
  _tmLast = tmNow;
  Ease(pen, dt);
  Sway(pen, dt);
  UseFont(0);
  ReadFont();
  if (us_bTestHudBlack) pdp->Fill(C_BLACK | CT_OPAQUE);
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  BatchOn();
  int aiVp[4];
  vmdraw::GetViewport(aiVp);
  DrawVignette((FLOAT)aiVp[2], (FLOAT)aiVp[3]);
  HudCamera(aiVp);
  _bDump = us_iHudDump > 0;
  _fDumpW = (FLOAT)aiVp[2];
  _fDumpH = (FLOAT)aiVp[3];
  if (_bDump) US_LOG(SB_TAG " hud quads (screen %dx%d):\n", aiVp[2], aiVp[3]);
  // (its panels open from its first frame seen in a world)
  if (_bOpenDue) {
    _bOpenDue = FALSE;
    _tOpen = realtime::Now();
  }
  DrawGunCanvas();
  DrawStyleCanvas();
  // (the level's end window - drawn last of all, DrawLate: the crosshair and the bars gone meanwhile)
  const BOOL bEnd = endwindow::Up();
  _bDump = FALSE;
  if (us_iHudDump > 0) us_iHudDump--;
  if (!bEnd && Booted(BOOT_CROSSHAIR)) DrawCrosshair((FLOAT)aiVp[2], (FLOAT)aiVp[3]);
  if (us_bBossBar && !bEnd) {
    BossBarsStep(dt);
    DrawBossBars((FLOAT)aiVp[2], (FLOAT)aiVp[3]);
  }
  DrawLevelName((FLOAT)aiVp[2], (FLOAT)aiVp[3]);
  DrawDamageDebug((FLOAT)aiVp[2], (FLOAT)aiVp[3]);
  if (!bEnd) DrawHitMark((FLOAT)aiVp[2], (FLOAT)aiVp[3]);
  BatchOff();
  vmdraw::End();
  _ctDrawn++;
  _bDrawnNow = TRUE;
};

void DrawLate(CDrawPort *pdp) {
  // (the window's no longer drawn here, in the view: DrawEndWindow, over the whole frame)
  _bDrawnNow = FALSE;
};

void DrawEndWindow(CDrawPort *pdp) {
  // (over the whole frame, after all of Sam's: at a level's end his camera fades the screen out over its view - the
  // window drawn in the view went under it, seen through black, the owner, 2026-11-03. None under the game's menu)
  if (!endwindow::Up() || !us_bHud || pdp == NULL || GetGameAPI()->IsMenuOn() || _pNetwork->IsPlayingDemo()) return;
  if (!vmdraw::Ready() || _pGfx == NULL || _pGfx->GetCurrentAPI() != GAT_OGL) return;
  UseFont(0);
  ReadFont();
  vmdraw::Begin();
  if (!vmdraw::SameContext()) vmdraw::Forget();
  int aiVp[4];
  vmdraw::GetViewport(aiVp);
  HudCamera(aiVp);
  BatchOn();
  endwindow::Draw();
  BatchOff();
  vmdraw::End();
  _ctEndDrawn++;
};

void Shutdown(void) {
  if (_iSamInfo >= 0) _pShell->SetINDEX("hud_bShowInfo", _iSamInfo);
  if (_fSamCrosshair >= 0.0f) _pShell->SetFLOAT("hud_fCrosshairOpacity", _fSamCrosshair);
  _iSamInfo = -1;
  _fSamCrosshair = -1.0f;
};

CTString Status(void) {
  // (read as first needed)
  INDEX ctOk = 0, ctTried = 0;
  for (INDEX i = 0; i < PIC_COUNT; i++) {
    ctOk += _apic[i].bOk ? 1 : 0;
    ctTried += _apic[i].bTried ? 1 : 0;
  }
  return CTString(0, "hud %s: drawn %u, the end window %u; pictures %d read, %d missing, font %s; health %.0f (after "
    "%.0f, hard %.1f), "
    "stamina %.0f; Sam's %s, his crosshair %s (%u skipped); sway x%.2f (%s): off %.4f %.4f %.4f, turned %.2f %.2f deg "
    "(camera %.1f m/s, %.0f deg/s), not a number %u times (put back); its draws %s: %u pieces in %u draws",
    us_bHud ? "ULTRAKILL's" : "Sam's", _ctDrawn, _ctEndDrawn, ctOk, ctTried - ctOk, !_bFontRead ? "not read yet" :
    _bFontOk ? "read" : "MISSING", _fHp, _fHpAfter, _fAnti, _fStamina, _iSamInfo >= 0 ? "hidden" : "shown",
    _bCrosshairHooked ? "patched" : "NOT patched (its opacity)", _ctSamCrosshairs, us_fHudSway,
    us_bHudSwayUk ? "ULTRAKILL's" : "ours as tuned", _afSway[0], _afSway[1], _afSway[2], _afSway[3], _afSway[4],
    _fSwaySpeed, _fSwayTurnSpeed, _ctSwayFixed, us_bHudBatch ? "gathered" : "one by one", _ctBatchPieces,
    _ctBatchDraws) +
    BossBarsStatus();
};

void TestPoison(void) {
  for (INDEX i = 0; i < 5; i++) _afSway[i] = _afSwayV[i] = _afSwayRate[i] = finite::NotANumber();
};

// ---- a canvas in the world (the shop's screen)
static void WQuadTex(const WorldCanvas &wc, FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, COLOR col, unsigned int uTex,
  FLOAT u0, FLOAT v0, FLOAT u1, FLOAT v1) {
  if (x1 <= x0 || y1 <= y0 || (col & 0xFF) == 0) return;
  const FLOAT3D av[4] = { wc.o + wc.ux * x0 + wc.uy * y0, wc.o + wc.ux * x1 + wc.uy * y0, wc.o + wc.ux * x0 + wc.uy * y1,
    wc.o + wc.ux * x1 + wc.uy * y1 };
  float afPos[12];
  for (INDEX k = 0; k < 4; k++) { afPos[k * 3] = av[k](1); afPos[k * 3 + 1] = av[k](2); afPos[k * 3 + 2] = av[k](3); }
  const float afUV[8] = { u0, v1, u1, v1, u0, v0, u1, v0 };
  const UBYTE r = (UBYTE)(col >> 24), g = (UBYTE)(col >> 16), b = (UBYTE)(col >> 8), al = (UBYTE)col;
  const UBYTE aub[16] = { r, g, b, al,  r, g, b, al,  r, g, b, al,  r, g, b, al };
  const unsigned int auIdx[6] = { 0, 1, 2, 2, 1, 3 };
  vmdraw::DrawWorld(wc.afProj, wc.afRange, uTex, afPos, afUV, aub, 4, auIdx, 6, 2);
};

void WQuad(const WorldCanvas &wc, FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, COLOR col) {
  WQuadTex(wc, x0, y0, x1, y1, col, 0, 0.0f, 0.0f, 1.0f, 1.0f);
};

void WFrame(const WorldCanvas &wc, FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT fW, COLOR col) {
  WQuad(wc, x0, y0, x1, y0 + fW, col);
  WQuad(wc, x0, y1 - fW, x1, y1, col);
  WQuad(wc, x0, y0 + fW, x0 + fW, y1 - fW, col);
  WQuad(wc, x1 - fW, y0 + fW, x1, y1 - fW, col);
};

void WFont(INDEX iFont) { _iWFont = iFont; };

FLOAT WTextWidth(const char *str, FLOAT fSize) {
  UseFont(_iWFont);
  ReadFont();
  return TextWidth(str, fSize);
};

void WText(const WorldCanvas &wc, const char *str, FLOAT x, FLOAT y, FLOAT fSize, INDEX iAlign, COLOR col) {
  UseFont(_iWFont);
  ReadFont();
  if (!_bFontOk) return;
  const unsigned int uFont = PicGL(_iFontNow == 1 ? PIC_TAHOMA : PIC_FONT);
  if (uFont == 0) return;
  const FLOAT k = fSize / _fPoint;
  FLOAT fPen = x - (iAlign == 1 ? TextWidth(str, fSize) * 0.5f : iAlign == 2 ? TextWidth(str, fSize) : 0.0f);
  const FLOAT fBase = y - _fCapMid * k;
  const FLOAT PAD = 2.0f;
  for (const char *pch = str; *pch != 0; pch++) {
    const INDEX i = (UBYTE)*pch;
    if (i >= 128 || !_ag[i].bHas) continue;
    const Glyph &g = _ag[i];
    if (g.w > 0.0f && g.h > 0.0f) {
      const FLOAT l = fPen + (g.bx - PAD) * k, t = fBase + (g.by + PAD) * k;
      const FLOAT r = l + (g.w + 2.0f * PAD) * k, b = t - (g.h + 2.0f * PAD) * k;
      WQuadTex(wc, l, b, r, t, col, uFont, (g.x - PAD) / _fAtlasW, (g.y - PAD) / _fAtlasH, (g.x + g.w + PAD) / _fAtlasW,
        (g.y + g.h + PAD) / _fAtlasH);
    }
    fPen += g.adv * k;
  }
};

void WZap(const WorldCanvas &wc, BOOL bX, FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, FLOAT fFill, COLOR col, INDEX iOrigin,
  BOOL bClockwise) {
  const unsigned int uTex = PicGL(bX ? PIC_ZAPX : PIC_ZAPTIMER);
  if (uTex == 0) return;
  if (bX) {
    WQuadTex(wc, x0, y0, x1, y1, col, uTex, 0.0f, 0.0f, 1.0f, 1.0f);
    return;
  }
  // (filled round from its origin - Unity's Origin360: 0 the bottom, 1 the right, 2 the top, 3 the left - its way as its
  // Image's fillClockwise: a fan from its middle to its edge, a point at each corner it passes. The nailgun's from the top
  // the other way round, the launcher's from its right: ours went clockwise from the top for both)
  const FLOAT fFrom = iOrigin == 0 ? 270.0f : iOrigin == 1 ? 0.0f : iOrigin == 3 ? 180.0f : 90.0f;
  const FLOAT fWay = bClockwise ? -1.0f : 1.0f;
  fFill = Clamp(fFill, 0.0f, 1.0f);
  if (fFill <= 0.0f || (col & 0xFF) == 0) return;
  const FLOAT cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f, hx = (x1 - x0) * 0.5f, hy = (y1 - y0) * 0.5f;
  float afPos[12 * 3], afUV[12 * 2];
  UBYTE aub[12 * 4];
  unsigned int auIdx[10 * 3];
  INDEX ct = 0, ctI = 0;
  const UBYTE r = (UBYTE)(col >> 24), g = (UBYTE)(col >> 16), b = (UBYTE)(col >> 8), al = (UBYTE)col;
  #define PT(fx, fy) { const FLOAT3D v = wc.o + wc.ux * (cx + (fx) * hx) + wc.uy * (cy + (fy) * hy); \
    afPos[ct * 3] = v(1); afPos[ct * 3 + 1] = v(2); afPos[ct * 3 + 2] = v(3); \
    afUV[ct * 2] = 0.5f + 0.5f * (fx); afUV[ct * 2 + 1] = 0.5f - 0.5f * (fy); \
    aub[ct * 4] = r; aub[ct * 4 + 1] = g; aub[ct * 4 + 2] = b; aub[ct * 4 + 3] = al; ct++; }
  PT(0.0f, 0.0f);
  const FLOAT fEnd = fFill * 360.0f;
  for (FLOAT a = 0.0f;; a += 45.0f) {
    const FLOAT aa = Min(a, fEnd);
    const FLOAT th = fFrom + fWay * aa;
    const FLOAT dx = Cos(th), dy = Sin(th), t = 1.0f / Max(Abs(dx), Abs(dy));
    PT(dx * t, dy * t);
    if (ct > 2) { auIdx[ctI++] = 0; auIdx[ctI++] = ct - 2; auIdx[ctI++] = ct - 1; }
    if (aa >= fEnd) break;
  }
  #undef PT
  vmdraw::DrawWorld(wc.afProj, wc.afRange, uTex, afPos, afUV, aub, ct, auIdx, ctI, 2);
};

void WIcon(const WorldCanvas &wc, INDEX iGun, BOOL bAlt, FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, COLOR col) {
  // (an alternative: the revolvers' own icons, the shotguns' Jackhammers)
  const INDEX iPic = bAlt ? (iGun == 1 ? PIC_APIERCER : iGun == 2 ? PIC_AMARKSMAN : iGun == 4 ? PIC_HAMMER :
    iGun == 8 ? PIC_HAMMERPUMP : iGun == 9 ? PIC_HAMMERSAW : iGun == 10 ? PIC_SAWMAG : iGun == 11 ? PIC_SAWHEAT :
    iGun == 12 ? PIC_SAWZAP : PIC_ASHARP) :
    iGun == 1 ? PIC_PIERCER : iGun == 2 ? PIC_MARKSMAN : iGun == 4 ? PIC_SHOTGUN : iGun == 7 ? PIC_SHARP :
    iGun == 8 ? PIC_PUMP : iGun == 9 ? PIC_SAW : iGun == 10 ? PIC_NAILMAG : iGun == 11 ? PIC_NAILHEAT : iGun == 12 ? PIC_NAILZAP :
    iGun == 13 ? PIC_RAILE : iGun == 14 ? PIC_RAILS : iGun == 15 ? PIC_RAILM : iGun == 5 ? PIC_ROCKET : iGun == 3 ? PIC_CANNON :
    iGun == 6 ? PIC_FLAMER : PIC_PIERCER;
  const unsigned int uTex = PicGL(iPic);
  if (uTex != 0) WQuadTex(wc, x0, y0, x1, y1, col, uTex, 0.0f, 0.0f, 1.0f, 1.0f);
};

// ---- the level's end window's canvas (its FinishCanvas: the HUD camera's, a unit ahead, 880 x 800 at 0.002)
static Canvas _cFinish = { 0.0f, 0.0f, 1.0f, 0.0f, 0.002f, 0.002f, 0.001f };
static Frame _frFinish = { &_cFinish, -440.0f, -400.0f, 1.0f, 1.0f, 0.0f };

BOOL CanDraw(void) { return us_bHud && _pGfx != NULL && _pGfx->GetCurrentAPI() == GAT_OGL; };

void FDrop(FLOAT fDrop) { _cFinish.oy = -fDrop; };

void FScale(FLOAT px, FLOAT py, FLOAT sx, FLOAT sy) {
  // (a point p of it drawn at its pivot + (p - pivot) x scale; the frame from the canvas's middle)
  _frFinish.x = px * (1.0f - sx) - 440.0f;
  _frFinish.y = py * (1.0f - sy) - 400.0f;
  _frFinish.sx = sx;
  _frFinish.sy = sy;
};

void FPanel(FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, COLOR col) { Slice(_frFinish, x0, y0, x1, y1, col, PIC_RLARGE, 37.0f); };

void FRect(FLOAT x0, FLOAT y0, FLOAT x1, FLOAT y1, COLOR col) { Quad(_frFinish, x0, y0, x1, y1, col); };

void FText(const char *str, FLOAT x, FLOAT y, FLOAT fSize, INDEX iAlign, COLOR col, BOOL bBaseline) {
  Text(_frFinish, str, x, y, fSize, iAlign, col, bBaseline);
};

FLOAT FTextWidth(const char *str, FLOAT fSize) {
  UseFont(0);
  ReadFont();
  return TextWidth(str, fSize);
};

void FLines(FLOAT fSize, FLOAT &fAscent, FLOAT &fLine) {
  UseFont(0);
  ReadFont();
  fAscent = _fAscent * fSize / _fPoint;
  fLine = _fLine * fSize / _fPoint;
};

}; // namespace
