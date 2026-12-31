/* UltraSam - Sam's lerp between the ticks counted in whole ticks (EvenLerp.h).
 *
 * Sam's (CSessionState::SetLerpFactor, the 1.10 source): the factor = 1 - (game time since an anchor - real time since it
 * x the accelerators) / a tick, clamped to 0..1, the anchor set anew at each clamp. His game time is a float a tick adds
 * 0.05 to (the server's srv_tmLastProcessedTick += TickQuantum), and the float's step grows with it: from 2048 s a tick
 * adds 0.05005, from 4096 s 0.0498, from 16384 s 0.0508 - while the ticks come 20 a real second all the same (the timer's
 * interrupt, one ServerLoop each). His factor ran 0.1-0.4 % a tick off the real time, met its clamp every few ticks and
 * each clamp anchored it anew at that frame's moment: from an hour of one game on, the picture between the ticks
 * followed the ticks' uneven coming (the timer's interrupt's ~1 ms) instead of the real time (measured, 2026-11-15:
 * its error 0.002-0.04 ms a frame at game time 20 s, 0.05-0.12 ms - max 1.5 - at 10700 s).
 *
 * Ours: the same factors, clamps and anchors (his own fields), the same accelerators, the same 1.0 with net_bLerping off -
 * only the game time since the anchor counted in whole ticks (each one the step his float adds at that size) and the real
 * time in the counter's integers, then in doubles. A long while without a clamp the anchor moves up to the last tick,
 * the factor unchanged (the whole ticks counted over a short span: the step a tick adds changes where his time doubles).
 * The picture only: the ticks, the waits and the timers of the game's logic are all Sam's (Classics Patch's FixTimers
 * changes those - not this). */
#include "StdH.h"
#include "EvenLerp.h"
#include "SBridge.h"
#include "ShellVar.h"
#include "TimeStop.h"
#include <math.h>

namespace evenlerp {

INDEX us_bEvenLerp = TRUE;
INDEX us_bEvenLerpCheck = FALSE;
INDEX us_iEvenLerpLog = 0;
static CTimerValue _tvLogFrom = __int64(0);

typedef void (CSessionState::*CSetLerpFactor)(CTimerValue tvNow);
static CSetLerpFactor _pSetLerpFactor = NULL;
static BOOL _bHooked = FALSE;
static ShellVar<INDEX> _net_bLerping("net_bLerping");

// the whole ticks over which an anchor is moved up
static const DOUBLE MOVE_AFTER = 16.0;

// what happened (ours: on; the check's: its copies)
struct Counts {
  ULONG ctFrames, ctClamped, ctMoved;
};
static Counts _cOurs = { 0, 0, 0 };
static Counts _cCheck = { 0, 0, 0 };

// The check: Sam's own runs; ours beside it on copies of his anchors, the factors compared
static BOOL _bCheckWas = FALSE;
static CTimerValue _tvCheck1 = __int64(0), _tvCheck2 = __int64(0);
static TIME _tmCheck1 = -1.0f, _tmCheck2 = -1.0f;
static ULONG _ctCompared = 0, _ctSamAnchored = 0;
static DOUBLE _dSq1 = 0.0, _dMax1 = 0.0, _dSq2 = 0.0, _dMax2 = 0.0;
static __int64 _llSamAnchor = 0, _llSamAnchor2 = 0;
static TIME _tmSamAnchor = -1.0f, _tmSamAnchor2 = -1.0f;

// What one tick adds to Sam's float game time at its size (his float's step there, 0.05 rounded to it).
static TIME Step(TIME tm) {
  volatile TIME tmNext = tm + _pTimer->TickQuantum;
  const TIME tmStep = tmNext - tm;
  return tmStep > 0.0f ? tmStep : _pTimer->TickQuantum;
};

// One factor - Sam's two: the primary from the newest tick predicted, the secondary from the last processed.
static FLOAT Factor(CTimerValue &tvInit, TIME &tmInit, TIME tmLastTick, const CTimerValue &tvNow, DOUBLE dRate,
  Counts &c) {
  const TIME q = _pTimer->TickQuantum;
  c.ctFrames++;
  // (lerping never set before: from now)
  if (tmInit < 0) {
    tvInit = tvNow;
    tmInit = tmLastTick;
  }
  // the ticks since the anchor, whole
  const DOUBLE dTicks = floor((DOUBLE)(tmLastTick - tmInit) / (DOUBLE)Step(tmLastTick) + 0.5);
  // the real time since it as fast as the game's now
  const DOUBLE dReal = (tvNow - tvInit).GetSeconds() * dRate;
  const DOUBLE dFactor = 1.0 - (dTicks * q - dReal) / q;
  // (Sam's clamps: the anchor anew)
  if (dFactor < 0.0) {
    tvInit = tvNow;
    tmInit = tmLastTick - q;
    c.ctClamped++;
    return 0.0f;
  }
  if (dFactor > 1.0) {
    tvInit = tvNow;
    tmInit = tmLastTick;
    c.ctClamped++;
    return 1.0f;
  }
  // (a long while without one: the anchor up to the last tick, the factor the same)
  if (dTicks >= MOVE_AFTER && dRate > 1e-6) {
    const __int64 llMove = (__int64)floor(dTicks * q / dRate * (DOUBLE)_pTimer->tm_llPerformanceCounterFrequency + 0.5);
    tvInit.tv_llValue += llMove;
    tmInit = tmLastTick;
    c.ctMoved++;
  }
  return (FLOAT)dFactor;
};

static DOUBLE Rate(void) {
  return (DOUBLE)_pNetwork->ga_fGameRealTimeFactor * (DOUBLE)_pNetwork->ga_sesSessionState.ses_fRealTimeFactor;
};

// After Sam's own: ours on the copies, the factors he set compared (not while a time stop holds the lerp its own way).
static void Check(CSessionState &ses, const CTimerValue &tvNow) {
  if (!_bCheckWas) {
    _tvCheck1 = ses.ses_tvInitialization;
    _tmCheck1 = ses.ses_tmInitializationTick;
    _tvCheck2 = ses.ses_tvInitialization2;
    _tmCheck2 = ses.ses_tmInitializationTick2;
    _cCheck.ctFrames = _cCheck.ctClamped = _cCheck.ctMoved = 0;
    _ctCompared = _ctSamAnchored = 0;
    _dSq1 = _dMax1 = _dSq2 = _dMax2 = 0.0;
    _llSamAnchor = ses.ses_tvInitialization.tv_llValue;
    _tmSamAnchor = ses.ses_tmInitializationTick;
    _llSamAnchor2 = ses.ses_tvInitialization2.tv_llValue;
    _tmSamAnchor2 = ses.ses_tmInitializationTick2;
  }
  const DOUBLE dRate = Rate();
  const FLOAT f1 = Factor(_tvCheck1, _tmCheck1, ses.ses_tmPredictionHeadTick, tvNow, dRate, _cCheck);
  const FLOAT f2 = Factor(_tvCheck2, _tmCheck2, ses.ses_tmLastProcessedTick, tvNow, dRate, _cCheck);
  // (Sam's own anchors set anew: his clamps, both factors' - as ours are counted)
  if (ses.ses_tvInitialization.tv_llValue != _llSamAnchor || ses.ses_tmInitializationTick != _tmSamAnchor) {
    if (_bCheckWas) _ctSamAnchored++;
    _llSamAnchor = ses.ses_tvInitialization.tv_llValue;
    _tmSamAnchor = ses.ses_tmInitializationTick;
  }
  if (ses.ses_tvInitialization2.tv_llValue != _llSamAnchor2 || ses.ses_tmInitializationTick2 != _tmSamAnchor2) {
    if (_bCheckWas) _ctSamAnchored++;
    _llSamAnchor2 = ses.ses_tvInitialization2.tv_llValue;
    _tmSamAnchor2 = ses.ses_tmInitializationTick2;
  }
  if (timestop::LerpHeld()) return;
  const DOUBLE d1 = fabs((DOUBLE)f1 - (DOUBLE)_pTimer->GetLerpFactor()) * _pTimer->TickQuantum * 1000.0;
  const DOUBLE d2 = fabs((DOUBLE)f2 - (DOUBLE)_pTimer->GetLerpFactor2()) * _pTimer->TickQuantum * 1000.0;
  _ctCompared++;
  _dSq1 += d1 * d1;
  _dSq2 += d2 * d2;
  if (d1 > _dMax1) _dMax1 = d1;
  if (d2 > _dMax2) _dMax2 = d2;
};

// Tests: each frame's factor, its tick and anchor (us_iEvenLerpLog - the frames still to log): when the ticks came, how
// the factor went between them
static void LogFrame(CSessionState &ses, const CTimerValue &tvNow, const char *strWhose) {
  if (us_iEvenLerpLog <= 0) {
    _tvLogFrom.tv_llValue = 0;
    return;
  }
  us_iEvenLerpLog--;
  if (_tvLogFrom.tv_llValue == 0) _tvLogFrom = tvNow;
  CPrintF(SB_TAG " even lerp frame (%s): %.4f ms, tick %.4f, factor %.5f, anchor %.4f ms at tick %.4f\n", strWhose,
    (tvNow - _tvLogFrom).GetSeconds() * 1000.0, ses.ses_tmPredictionHeadTick, _pTimer->GetLerpFactor(),
    (ses.ses_tvInitialization - _tvLogFrom).GetSeconds() * 1000.0, ses.ses_tmInitializationTick);
};

class CSessionStateHook : public CSessionState {
public:
  void P_SetLerpFactor(CTimerValue tvNow);
};

void CSessionStateHook::P_SetLerpFactor(CTimerValue tvNow) {
  const BOOL bLerping = _net_bLerping.Get(TRUE);
  if (!us_bEvenLerp || us_bEvenLerpCheck || !bLerping) {
    (this->*_pSetLerpFactor)(tvNow);
    if (us_bEvenLerpCheck && bLerping) {
      Check(*this, tvNow);
      _bCheckWas = TRUE;
    } else {
      _bCheckWas = FALSE;
    }
    LogFrame(*this, tvNow, "Sam's");
    return;
  }
  _bCheckWas = FALSE;
  const DOUBLE dRate = Rate();
  const FLOAT fFactor = Factor(ses_tvInitialization, ses_tmInitializationTick, ses_tmPredictionHeadTick, tvNow, dRate,
    _cOurs);
  const FLOAT fFactor2 = Factor(ses_tvInitialization2, ses_tmInitializationTick2, ses_tmLastProcessedTick, tvNow, dRate,
    _cOurs);
  _pTimer->SetLerp(fFactor);
  _pTimer->SetLerp2(fFactor2);
  _pTimer->SetCurrentTick(ses_tmPredictionHeadTick);
  LogFrame(*this, tvNow, "ours");
};

void Init(void) {
  _pSetLerpFactor = &CSessionState::SetLerpFactor;
  HFuncPatch hPatch = CreatePatch(_pSetLerpFactor, &CSessionStateHook::P_SetLerpFactor,
    "UltraSam: CSessionState::SetLerpFactor()");
  _bHooked = hPatch != NULL && hPatch->IsPatched();
  if (!_bHooked) CPrintF(SB_TAG " even lerp: couldn't hook CSessionState::SetLerpFactor - Sam's own\n");
};

CTString Status(void) {
  CTString str;
  if (!_bHooked) return "even lerp: not hooked - Sam's own";
  str.PrintF("even lerp: %s; ours: %u factors, clamped %u, anchor moved up %u",
    us_bEvenLerpCheck ? "Sam's own, ours beside it" : (us_bEvenLerp ? "ours" : "Sam's own"),
    _cOurs.ctFrames, _cOurs.ctClamped, _cOurs.ctMoved);
  if (_ctCompared > 0) {
    CTString strCheck;
    strCheck.PrintF("; check: %u frames, ours against Sam's %.4f ms RMS (max %.3f), the secondary %.4f (max %.3f); "
      "anchored anew - Sam's %u, ours %u (moved up %u)", _ctCompared, sqrt(_dSq1 / _ctCompared), _dMax1,
      sqrt(_dSq2 / _ctCompared), _dMax2, _ctSamAnchored, _cCheck.ctClamped, _cCheck.ctMoved);
    str += strCheck;
  }
  return str;
};

}; // namespace
