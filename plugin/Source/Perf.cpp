/* UltraSam - what our parts cost. See Perf.h. */
#include "StdH.h"
#include "Perf.h"
#include "VmDraw.h"
#include "SBridge.h"
#include "GameTime.h"
#include <psapi.h>

namespace perf {

static const char *const _astrPart[PART_COUNT] = { "doll", "coins", "effects", "cannon", "crit", "viewmodel", "fist",
  "blood", "hud", "v1 body", "frame hook", "tick hook", "action hook", "movement hook", "effects worked out", "effects built",
  "effects drawn",
  "effects trails", "effects built on the helper thread", "effects waited for", "the gun skinned on the helper thread" };
static double _adSum[PART_COUNT], _adMax[PART_COUNT], _adThisFrame[PART_COUNT];
static const char *const _astrSub[SUB_COUNT] = { "particles", "chunks", "shotgun", "rockets", "pickups", "firstroom", "nailgun", "rail", "drill", "shop", "saw", "gasoline", "checkpoints",
  "enemy shots",
  "pickups' look for", "pickups' resolve", "pickups' holders", "pickups' light", "pickups' draw", "pickups' rays",
  "gun skinned", "gun's light read", "gun's GL", "hud's GL" };
static double _adSub[SUB_COUNT], _adSubFrame[SUB_COUNT], _adSubMax[SUB_COUNT];

void AddSub(Sub s, double d) {
  _adSub[s] += d;
  _adSubFrame[s] += d;
};
static double _adDraws[DRAWS_COUNT];
void AddDraws(Draws d, unsigned long ct) { _adDraws[d] += (double)ct; };
static const char *const _astrTickSub[TS_COUNT] = { "tests", "feel", "death", "doll", "coins", "shotgun", "rockets", "chunks", "gasoline", "firstroom", "nailgun", "rail", "drill", "levelname", "hammer", "shop", "sharp", "hits", "timestop", "saw", "blast", "cannon", "items", "dualwield", "fist", "hook", "knockback", "damage", "blood", "style", "levelstats", "oob",
  "enemy shots",
  "sweeps' world", "sweeps' models", "movement" };
static double _adTickSub[TS_COUNT], _adTickSubNow[TS_COUNT], _adTickSubMax[TS_COUNT], _adTickSubAll[TS_COUNT];
void AddTickSub(TickSub s, double d) {
  _adTickSub[s] += d;
  _adTickSubNow[s] += d;
  _adTickSubAll[s] += d;
};
const double *TickSubsAll(void) { return _adTickSubAll; };
const char *TickSubName(INDEX i) { return i >= 0 && i < TS_COUNT ? _astrTickSub[i] : "?"; };
static ULONG _ctStepsFrame = 0;
static double _dFrameFrom = -1.0, _dFrameSum = 0.0, _dFrameMax = 0.0, _dOursMax = 0.0;
static ULONG _ctFrames = 0, _ctReads = 0, _ctReadsThisFrame = 0, _ctReadsMax = 0, _ctSteps = 0, _ctActions = 0;
static double _dFrom = -1.0;
static ULONG _ctHitch33 = 0, _ctHitch100 = 0;   // frames over 33 ms (under 30 fps) and over 100 ms: hitches
static double _adFrames[512];   // the last frames' times: the slowest of them (a hitch)

double Now(void) {
  // (from its first ask, the counter's ticks subtracted whole: from the PC's start a week up is ~600000 s - in Sam's
  // 24-bit FPU a double that big goes in 1/16 s steps; RealTime.h)
  static LARGE_INTEGER liFreq = { 0 }, liBase = { 0 };
  if (liFreq.QuadPart == 0) {
    QueryPerformanceFrequency(&liFreq);
    QueryPerformanceCounter(&liBase);
  }
  LARGE_INTEGER li;
  QueryPerformanceCounter(&li);
  return (double)(li.QuadPart - liBase.QuadPart) / (double)liFreq.QuadPart;
};

void Add(Part p, double d) {
  _adSum[p] += d;
  _adThisFrame[p] += d;
  if (p == STEP_HOOK) {
    _ctSteps++;
    _ctStepsFrame++;
    if (d > _adMax[p]) _adMax[p] = d;
    // (the tick's modules: their worst ticks)
    for (INDEX i = 0; i < TS_COUNT; i++) {
      if (_adTickSubNow[i] > _adTickSubMax[i]) _adTickSubMax[i] = _adTickSubNow[i];
      _adTickSubNow[i] = 0.0;
    }
  }
  if (p == ACTION_HOOK) _ctActions++;
  if (p == MOVE_HOOK && d > _adMax[p]) _adMax[p] = d;
};

static ULONG _ulFrame = 0;

// Sam's parts of a frame (s summed): from the last frame's end to its draw (his ticks - the world's entities - and the
// frame shown before them), his world drawn, ours (the view's parts above), his rest (his HUD, console, menus)
static double _adMark[MARK_COUNT];
static BOOL _abMark[MARK_COUNT];
static double _dSamTicks = 0.0, _dSamWorld = 0.0, _dSamRest = 0.0, _dSamTicksMax = 0.0, _dSamWorldMax = 0.0;
static double _dLastFrameEnd = -1.0;

void Marked(Mark m) {
  // (the first of each a frame: a view drawn twice - a mirror - counts in the world)
  if (_abMark[m]) return;
  _abMark[m] = TRUE;
  _adMark[m] = Now();
};
static double _dInWorldSpan = 0.0;
void InWorldSpan(double d) { _dInWorldSpan += d; };
static LastParts _lp = { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, FALSE, 0.0, 0 };
const LastParts &Last(void) { return _lp; };
ULONG Frame(void) { return _ulFrame; };
static double _dFrameEased = 0.0, _dFrameAt = -1.0;
FLOAT Fps(void) { return _dFrameEased > 1e-6 ? (FLOAT)(1.0 / _dFrameEased) : 0.0f; };

// The session's own record (the owner's stream, 2026-11-15: all of TFE in one game, the Great Pyramid "heavy" after 3.5 h
// - his game's log the one witness, and nothing in it said how the frames went): a line a minute - the minute's frames in
// a level (the menu, a pause not counted; their times by the counter's ticks subtracted whole - exact however long the
// game's been up, where Now()'s seconds go in ~1 ms steps by then in Sam's 24-bit FPU), ours and Sam's parts, the game's
// memory and addresses, his shadow cache, the world's entities, the game's clock against the real one
INDEX us_bSessionLog = TRUE;
static double _dLastOurs = 0.0, _dLastTicks = 0.0, _dLastWorld = 0.0;
static BOOL _bLastSam = FALSE;
static LARGE_INTEGER _liMinFreq = { 0 }, _liMinStart = { 0 }, _liMinFrom = { 0 }, _liMinFrame = { 0 };
static double _dMinSum = 0.0, _dMinMax = 0.0, _dMinOurs = 0.0, _dMinTicks = 0.0, _dMinWorld = 0.0;
static ULONG _ctMin = 0, _ctMinSam = 0, _ctMin33 = 0;
static ULONG _actMinBins[1001];   // the minute's frames by 0.1 ms (the last: 100 ms or more) - its 99%
static double ClockRms(void);

typedef BOOL (WINAPI *CGetPmi)(HANDLE, PROCESS_MEMORY_COUNTERS *, DWORD);

static void Minute(void) {
  if (_liMinFreq.QuadPart == 0) {
    QueryPerformanceFrequency(&_liMinFreq);
    QueryPerformanceCounter(&_liMinStart);
    _liMinFrom = _liMinStart;
  }
  LARGE_INTEGER li;
  QueryPerformanceCounter(&li);
  const BOOL bPlay = GetGameAPI()->IsGameOn() && !GetGameAPI()->IsMenuOn() && !_pNetwork->IsPaused();
  if (_liMinFrame.QuadPart != 0 && bPlay) {
    const double d = (double)(LONG)Min(li.QuadPart - _liMinFrame.QuadPart, (__int64)0x7FFFFFFF) / (double)_liMinFreq.QuadPart;
    _ctMin++;
    _dMinSum += d;
    if (d > _dMinMax) _dMinMax = d;
    if (d > 1.0 / 30.0) _ctMin33++;
    _actMinBins[Min((INDEX)(d * 10000.0), (INDEX)1000)]++;
    _dMinOurs += _dLastOurs;
    if (_bLastSam) {
      _ctMinSam++;
      _dMinTicks += _dLastTicks;
      _dMinWorld += _dLastWorld;
    }
  }
  _liMinFrame = li;
  if (li.QuadPart - _liMinFrom.QuadPart < _liMinFreq.QuadPart * 60) return;
  _liMinFrom = li;
  if (us_bSessionLog && _ctMin > 0) {
    ULONG ct99 = 0, iBin = 0;
    for (; iBin < 1000 && ct99 + _actMinBins[iBin] < _ctMin - _ctMin / 100; iBin++) ct99 += _actMinBins[iBin];
    // (the game's memory - its own - and its addresses taken: a 32-bit game, 4 GB at most)
    static CGetPmi pGetPmi = (CGetPmi)GetProcAddress(GetModuleHandleA("kernel32.dll"), "K32GetProcessMemoryInfo");
    PROCESS_MEMORY_COUNTERS_EX pmc;
    memset(&pmc, 0, sizeof(pmc));
    if (pGetPmi != NULL) pGetPmi(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pmc, sizeof(pmc));
    MEMORYSTATUSEX ms;
    ms.dwLength = sizeof(ms);
    GlobalMemoryStatusEx(&ms);
    ULONG ctShadows = 0;
    if (_pGfx != NULL) {
      FOREACHINLIST(CShadowMap, sm_lnInGfx, _pGfx->gl_lhCachedShadows, itsm) ctShadows++;
    }
    CWorld *pwo = IWorld::GetWorld();
    const INDEX ctEntities = pwo != NULL ? pwo->wo_cenEntities.Count() : 0;
    const double dMinutes = (double)(LONG)((li.QuadPart - _liMinStart.QuadPart) / _liMinFreq.QuadPart) / 60.0;
    const double k = 1000.0 / _ctMin, kS = _ctMinSam > 0 ? 1000.0 / _ctMinSam : 0.0;
    CPrintF(SB_TAG " session %.0f min: %s, game tick %.1f; the minute in play: %u frames, %.0f fps, frame %.2f ms (99%% "
      "under %.1f, max %.1f; %u over 33 ms); ours %.2f ms, Sam's ticks %.2f, world %.2f; memory %lu MB own, %lu MB of "
      "addresses; %u shadow maps cached, %d entities; the game's clock off %.3f ms a frame\n", dMinutes,
      pwo != NULL ? pwo->wo_fnmFileName.FileName().str_String : "no world", _pTimer->CurrentTick(), _ctMin,
      _ctMin / Max(_dMinSum, 0.001), _dMinSum * k, (iBin + 1) * 0.1, _dMinMax * 1000.0, _ctMin33, _dMinOurs * k,
      _dMinTicks * kS, _dMinWorld * kS, (ULONG)(pmc.PrivateUsage >> 20),
      (ULONG)((ms.ullTotalVirtual - ms.ullAvailVirtual) >> 20), ctShadows, ctEntities, ClockRms() * 1000.0);
  }
  _ctMin = _ctMinSam = _ctMin33 = 0;
  _dMinSum = _dMinMax = _dMinOurs = _dMinTicks = _dMinWorld = 0.0;
  memset(_actMinBins, 0, sizeof(_actMinBins));
};

void FrameBegins(void) {
  _ulFrame++;
  const double dNow = Now();
  if (_dFrameAt >= 0.0) {
    const double d = Min(dNow - _dFrameAt, 1.0);
    _dFrameEased = _dFrameEased <= 0.0 ? d : _dFrameEased + (d - _dFrameEased) * Min(d / 0.5, 1.0);
  }
  _dFrameAt = dNow;
  static unsigned long _ulReadsWere = 0;
  const unsigned long ulReads = vmdraw::Reads();
  if (_dFrameFrom >= 0.0) {
    _ctReads += ulReads - _ulReadsWere;
    _ctReadsThisFrame += ulReads - _ulReadsWere;
  }
  _ulReadsWere = ulReads;
  static unsigned long _ulDrawsWere = 0;
  const unsigned long ulDraws = vmdraw::Draws();
  if (_dFrameFrom >= 0.0) _adDraws[DRAWS_ALL] += (double)(ulDraws - _ulDrawsWere);
  _ulDrawsWere = ulDraws;
  if (_dFrom < 0.0) _dFrom = dNow;
  if (_dFrameFrom >= 0.0) {
    const double d = dNow - _dFrameFrom;
    _adFrames[_ctFrames % 512] = d;
    _ctFrames++;
    _dFrameSum += d;
    if (d > _dFrameMax) _dFrameMax = d;
    if (d > 1.0 / 30.0) _ctHitch33++;
    if (d > 0.1) _ctHitch100++;
    double dOurs = 0.0;
    for (INDEX i = 0; i < PART_COUNT; i++) {
      if (i == STEP_HOOK || i == ACTION_HOOK || i == MOVE_HOOK) continue;
      if (_adThisFrame[i] > _adMax[i]) _adMax[i] = _adThisFrame[i];
      if (i >= EFX_SIM) continue;
      dOurs += _adThisFrame[i];
    }
    if (dOurs > _dOursMax) _dOursMax = dOurs;
    _dLastOurs = dOurs;
    _bLastSam = FALSE;
    _lp.dFrame = d;
    _lp.dOurs = dOurs;
    _lp.dHelper = _adThisFrame[EFX_HELPER] + _adThisFrame[VM_HELPER];
    _lp.dTickHook = _adThisFrame[STEP_HOOK] + _adThisFrame[MOVE_HOOK] + _adThisFrame[ACTION_HOOK];
    _lp.ctTicks = _ctStepsFrame;
    _lp.bSam = FALSE;
    // (Sam's parts, where all the marks came)
    if (_dLastFrameEnd >= 0.0 && _abMark[MARK_PREDRAW] && _abMark[MARK_VIEW_IN] && _abMark[MARK_VIEW_OUT] &&
      _abMark[MARK_POSTDRAW]) {
      const double dTicks = _adMark[MARK_PREDRAW] - _dLastFrameEnd;
      // (ours in his world's span - the effects worked out and asked of the helper before he draws: counted in ours)
      const double dWorld = Max(_adMark[MARK_VIEW_IN] - _adMark[MARK_PREDRAW] - _dInWorldSpan, 0.0);
      _bLastSam = TRUE;
      _dLastTicks = dTicks;
      _dLastWorld = dWorld;
      _lp.bSam = TRUE;
      _lp.dTicks = dTicks;
      _lp.dWorld = dWorld;
      _lp.dRest = dNow - _adMark[MARK_VIEW_OUT];
      _dSamTicks += dTicks;
      _dSamWorld += dWorld;
      _dSamRest += dNow - _adMark[MARK_VIEW_OUT];
      if (dTicks > _dSamTicksMax) _dSamTicksMax = dTicks;
      if (dWorld > _dSamWorldMax) _dSamWorldMax = dWorld;
    }
    if (_ctReadsThisFrame > _ctReadsMax) _ctReadsMax = _ctReadsThisFrame;
    for (INDEX i = 0; i < SUB_COUNT; i++) if (_adSubFrame[i] > _adSubMax[i]) _adSubMax[i] = _adSubFrame[i];
  }
  for (INDEX i = 0; i < PART_COUNT; i++) _adThisFrame[i] = 0.0;
  for (INDEX i = 0; i < SUB_COUNT; i++) _adSubFrame[i] = 0.0;
  _ctStepsFrame = 0;
  for (INDEX i = 0; i < MARK_COUNT; i++) _abMark[i] = FALSE;
  _dInWorldSpan = 0.0;
  _ctReadsThisFrame = 0;
  _dFrameFrom = dNow;
  _dLastFrameEnd = dNow;
  Minute();
};

// The game's clock against the real one, frame to frame (the owner's stream, 2026-11-15: the Great Pyramid "heavy" after
// ~10300 s of game time - Sam's time is a float, his FPU at 24 bits there: ~1 ms steps by then). Real - the counter's ticks
// subtracted whole, a frame's few thousand of them exact in any precision; the game's - Sam's lerped tick as drawn
static LARGE_INTEGER _liClockWas = { 0 };
static FLOAT _tmClockWas = -1.0f;
static double _dClockSq = 0.0, _dClockMax = 0.0, _dClockRms = 0.0, _dClockWinMax = 0.0;
static ULONG _ctClock = 0;
// (and the lerp factor alone - what the world's motion is drawn by, the camera's too - within one tick: its step against
// the real one's; apart from the sum above - the tick and the factor added in a float, what the animations are drawn by)
static FLOAT _fLerpWas = -1.0f, _tmTickWas = -1.0f;
static double _dLerpSq = 0.0, _dLerpMax = 0.0, _dLerpRms = 0.0, _dLerpWinMax = 0.0;
static ULONG _ctLerp = 0;
// (and ours drawn by - gametime::Drawn, the same sum in double: what our gun, effects, blood and HUD go by since
// 2026-11-20 - against the real one the same way)
static DOUBLE _tmDrawnWas = -1.0;
static double _dDrawnSq = 0.0, _dDrawnMax = 0.0, _dDrawnRms = 0.0, _dDrawnWinMax = 0.0;
static ULONG _ctDrawnClock = 0;

void GameClock(void) {
  static LARGE_INTEGER liFreq = { 0 };
  if (liFreq.QuadPart == 0) QueryPerformanceFrequency(&liFreq);
  LARGE_INTEGER li;
  QueryPerformanceCounter(&li);
  const FLOAT tm = _pTimer->GetLerpedCurrentTick();
  const FLOAT fLerp = _pTimer->GetLerpFactor(), tmTick = _pTimer->CurrentTick();
  if (_tmClockWas >= 0.0f && _liClockWas.QuadPart != 0) {
    const double dReal = (double)(LONG)(li.QuadPart - _liClockWas.QuadPart) / (double)liFreq.QuadPart;
    if (tmTick == _tmTickWas && _fLerpWas >= 0.0f && dReal > 0.0002 && dReal < 0.05 && fLerp >= _fLerpWas) {
      const double e = (double)(fLerp - _fLerpWas) * (double)_pTimer->TickQuantum - dReal;
      _dLerpSq += e * e;
      if (fabs(e) > _dLerpMax) _dLerpMax = fabs(e);
      if (++_ctLerp >= 512) {
        _dLerpRms = sqrt(_dLerpSq / _ctLerp);
        _dLerpWinMax = _dLerpMax;
        _dLerpSq = _dLerpMax = 0.0;
        _ctLerp = 0;
      }
    }
    const double dGame = (double)(tm - _tmClockWas);
    // (a quiet frame's only: a pause, a hitch, the ticks catching up - not the clock's steps; a second view of the same
    // frame - a mirror - not a frame)
    if (dReal > 0.0002 && dReal < 0.05 && dGame >= 0.0 && dGame < 0.1) {
      const double e = dGame - dReal;
      _dClockSq += e * e;
      if (fabs(e) > _dClockMax) _dClockMax = fabs(e);
      if (++_ctClock >= 512) {
        _dClockRms = sqrt(_dClockSq / _ctClock);
        _dClockWinMax = _dClockMax;
        _dClockSq = _dClockMax = 0.0;
        _ctClock = 0;
      }
    }
    const double dDrawn = gametime::Drawn() - _tmDrawnWas;
    if (_tmDrawnWas >= 0.0 && dReal > 0.0002 && dReal < 0.05 && dDrawn >= 0.0 && dDrawn < 0.1) {
      const double e = dDrawn - dReal;
      _dDrawnSq += e * e;
      if (fabs(e) > _dDrawnMax) _dDrawnMax = fabs(e);
      if (++_ctDrawnClock >= 512) {
        _dDrawnRms = sqrt(_dDrawnSq / _ctDrawnClock);
        _dDrawnWinMax = _dDrawnMax;
        _dDrawnSq = _dDrawnMax = 0.0;
        _ctDrawnClock = 0;
      }
    }
  }
  _tmDrawnWas = gametime::Drawn();
  _liClockWas = li;
  _tmClockWas = tm;
  _fLerpWas = fLerp;
  _tmTickWas = tmTick;
};

static double ClockRms(void) { return _dClockRms; };

CTString ClockStatus(void) {
  return CTString(0, "the game's clock against the real one: %.3f ms off a frame (RMS of the last 512 frames, max %.3f); "
    "its lerp factor alone %.3f ms off (max %.3f); ours drawn by %.3f ms off (max %.3f); game tick %.3f",
    _dClockRms * 1000.0, _dClockWinMax * 1000.0, _dLerpRms * 1000.0, _dLerpWinMax * 1000.0, _dDrawnRms * 1000.0,
    _dDrawnWinMax * 1000.0, _pTimer->CurrentTick());
};

// (the screen reads without the stall - vmdraw::AsyncRead - since the reset)
static unsigned long _ulAsyncFrom = 0, _ulForcedFrom = 0;

void Reset(void) {
  for (INDEX i = 0; i < PART_COUNT; i++) _adSum[i] = _adMax[i] = _adThisFrame[i] = 0.0;
  for (INDEX i = 0; i < SUB_COUNT; i++) _adSub[i] = _adSubFrame[i] = _adSubMax[i] = 0.0;
  for (INDEX i = 0; i < TS_COUNT; i++) _adTickSub[i] = _adTickSubNow[i] = _adTickSubMax[i] = 0.0;
  for (INDEX i = 0; i < DRAWS_COUNT; i++) _adDraws[i] = 0.0;
  _dFrameSum = _dFrameMax = _dOursMax = 0.0;
  _dSamTicks = _dSamWorld = _dSamRest = _dSamTicksMax = _dSamWorldMax = 0.0;
  _ctFrames = _ctReads = _ctReadsThisFrame = _ctReadsMax = _ctSteps = _ctActions = 0;
  _ctHitch33 = _ctHitch100 = 0;
  _dFrom = Now();
  _ulAsyncFrom = vmdraw::AsyncReads();
  _ulForcedFrom = vmdraw::AsyncForced();
  _dFrameFrom = -1.0;
};

CTString Status(void) {
  if (_ctFrames == 0) return "perf: no frames yet (us_PerfReset() starts it)";
  const double k = 1000.0 / _ctFrames;
  double dOurs = 0.0;
  CTString strParts;
  for (INDEX i = 0; i < PART_COUNT; i++) {
    if (i == STEP_HOOK || i == ACTION_HOOK || i == MOVE_HOOK || i >= EFX_SIM) continue;
    dOurs += _adSum[i];
    if (_adSum[i] * k < 0.005) continue;
    strParts += CTString(0, "%s%s %.3f (max %.2f)", strParts == "" ? "" : ", ", _astrPart[i], _adSum[i] * k,
      _adMax[i] * 1000.0);
  }
  // (the slowest 1% of the last frames: what a hitch is)
  const ULONG ct = Min(_ctFrames, (ULONG)512);
  double dP99 = 0.0;
  {
    double ad[512];
    for (ULONG i = 0; i < ct; i++) ad[i] = _adFrames[i];
    const ULONG iAt = ct - 1 - ct / 100;
    // (partial selection: enough for one number)
    for (ULONG i = 0; i <= iAt && i < ct; i++) {
      ULONG iMin = i;
      for (ULONG j = i + 1; j < ct; j++) if (ad[j] < ad[iMin]) iMin = j;
      const double d = ad[i]; ad[i] = ad[iMin]; ad[iMin] = d;
    }
    dP99 = ad[iAt];
  }
  // (the effects' modules: those over 0.005 ms a frame)
  CTString strSubs;
  for (INDEX i = 0; i < SUB_COUNT; i++) {
    if (_adSub[i] * k < 0.005) continue;
    strSubs += CTString(0, "%s%s %.3f", strSubs == "" ? "" : ", ", _astrSub[i], _adSub[i] * k);
    // (its worst frame, when a whole ms)
    if (_adSubMax[i] >= 0.001) strSubs += CTString(0, " (max %.1f)", _adSubMax[i] * 1000.0);
  }
  // (the tick hook's modules: those over 0.01 ms a tick)
  CTString strTicks;
  for (INDEX i = 0; i < TS_COUNT; i++) {
    const double dT = _ctSteps > 0 ? _adTickSub[i] * 1000.0 / _ctSteps : 0.0;
    if (dT < 0.01) continue;
    strTicks += CTString(0, "%s%s %.2f", strTicks == "" ? "" : ", ", _astrTickSub[i], dT);
    if (_adTickSubMax[i] >= 0.001) strTicks += CTString(0, " (max %.1f)", _adTickSubMax[i] * 1000.0);
  }
  const double dSpan = Now() - _dFrom;
  return CTString(0, "perf: %u frames in %.1f s (%.0f fps); frame %.2f ms (99%% under %.2f, max %.2f; %u over 33 ms, %u over 100); ours %.3f ms a "
    "frame (max %.2f): %s (the effects: worked out %.3f, built %.3f - its trails %.3f, drawn %.3f, on the helper thread %.3f, waited for it %.3f; by module: %s; the gun skinned on the helper thread %.3f); screen reads %.1f a frame (max %u), without the stall %.1f (%lu waited for); tick hook %.3f ms a tick (max %.2f, %u ticks; by module: %s), action "
    "hook %.3f ms, movement hook %.3f ms a tick (max %.2f); Sam's a frame: ticks and the frame shown %.2f ms (max %.2f), world drawn %.2f ms (max %.2f), "
    "his rest %.2f ms; our GL draws a frame %.1f (the gun's %.1f, the HUD's %.1f)", _ctFrames, dSpan, _ctFrames / Max(dSpan, 0.001), _dFrameSum * k, dP99 * 1000.0, _dFrameMax * 1000.0, _ctHitch33, _ctHitch100,
    dOurs * k, _dOursMax * 1000.0, strParts == "" ? "nothing" : strParts.str_String,
    _adSum[EFX_SIM] * k, _adSum[EFX_BUILD] * k, _adSum[EFX_TRAILS] * k, _adSum[EFX_GL] * k, _adSum[EFX_HELPER] * k,
    _adSum[EFX_WAIT] * k,
    strSubs == "" ? "none" : strSubs.str_String, _adSum[VM_HELPER] * k, (double)_ctReads / _ctFrames,
    _ctReadsMax, (double)(vmdraw::AsyncReads() - _ulAsyncFrom) / _ctFrames, vmdraw::AsyncForced() - _ulForcedFrom, _ctSteps > 0 ? _adSum[STEP_HOOK] * 1000.0 / _ctSteps : 0.0, _adMax[STEP_HOOK] * 1000.0, _ctSteps,
    strTicks == "" ? "none" : strTicks.str_String,
    _ctActions > 0 ? _adSum[ACTION_HOOK] * 1000.0 / _ctActions : 0.0,
    _ctSteps > 0 ? _adSum[MOVE_HOOK] * 1000.0 / _ctSteps : 0.0, _adMax[MOVE_HOOK] * 1000.0, _dSamTicks * k, _dSamTicksMax * 1000.0,
    _dSamWorld * k, _dSamWorldMax * 1000.0, _dSamRest * k, _adDraws[DRAWS_ALL] / _ctFrames,
    _adDraws[DRAWS_VM] / _ctFrames, _adDraws[DRAWS_HUD] / _ctFrames);
};

}; // namespace
