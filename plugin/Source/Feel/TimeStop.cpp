/* UltraSam - ULTRAKILL's stops of time. See TimeStop.h. */
#include "StdH.h"
#include "TimeStop.h"
#include "SBridge.h"
#include "Feel.h"
#include "RealTime.h"
#include <Engine/Sound/SoundLibrary.h>
#include <Engine/Sound/SoundData.h>
#include <Engine/Sound/SoundObject.h>
#include <vector>

namespace timestop {

INDEX us_bTimeStop = TRUE;
INDEX us_iTimeStopSeries = 0;
INDEX us_iTimeStopLog = 0;

static const FLOAT STILL = 0.0001f;   // the accelerator while still (not 0: nothing divides by 0)

static BOOL _bStopped = FALSE;
static BOOL _bFrozen = FALSE;         // held till let go (Hold)
static FLOAT _fFactorBefore = 1.0f;   // the accelerator as it was
static CTimerValue _tvEnd((__int64)0);   // the real moment the stop ends (the timer's own ticks: exact)
static FLOAT _fLength = 0.0f;         // s of the one going on (ULTRAKILL's currentStop)
static CTimerValue _tvStopStart;      // the real moment the one going on began
static FLOAT _fShifted = 0.0f;        // s the last one lasted
static ULONG _ctStops = 0;
static FLOAT _tmGameAt = 0.0f;        // the game's time as the stop began
static FLOAT _fGameWent = -1.0f;      // s the game's time went on during the last one (tests: 0 - or a tick it was in)
static FLOAT _tmGameEnd = 0.0f;       // the game's time and the real one as the last stop ended (tests: no catching up after)
static DOUBLE _tmRealEnd = 0.0;
static CTString _strLast = "none";
static std::vector<CSoundObject *> _apsoPaused;   // the sounds a TrueStop paused
static ULONG _ctSoundsPaused = 0, _ctSoundsThrough = 0;

// Every game sound playing (not the menu's) paused - the ones it pauses kept. The player's own gear goes on (Feel.h).
static void PauseSounds(void) {
  if (_pSound == NULL) return;
  _ctSoundsThrough = 0;
  CTSingleLock slSounds(&_pSound->sl_csSound, TRUE);
  FOREACHINLIST(CSoundData, sd_Node, _pSound->sl_ClhAwareList, itsd) {
    FOREACHINLIST(CSoundObject, so_Node, itsd->sd_ClhLinkList, itso) {
      CSoundObject *pso = itso;
      if ((pso->so_slFlags & SOF_NONGAME) || (pso->so_slFlags & SOF_PAUSED)) continue;
      if (!(pso->so_slFlags & (SOF_PLAY | SOF_PREPARE | SOF_LOADED))) continue;
      if (feel::GoesThroughStops(pso)) {
        _ctSoundsThrough++;
        continue;
      }
      pso->Pause();
      _apsoPaused.push_back(pso);
    }
  }
  _ctSoundsPaused = (ULONG)_apsoPaused.size();
};

// Those still there played on (looked for among the live ones: one gone meanwhile is never touched).
static void ResumeSounds(void) {
  if (_apsoPaused.empty() || _pSound == NULL) {
    _apsoPaused.clear();
    return;
  }
  CTSingleLock slSounds(&_pSound->sl_csSound, TRUE);
  FOREACHINLIST(CSoundData, sd_Node, _pSound->sl_ClhAwareList, itsd) {
    FOREACHINLIST(CSoundObject, so_Node, itsd->sd_ClhLinkList, itso) {
      CSoundObject *pso = itso;
      for (size_t i = 0; i < _apsoPaused.size(); i++) {
        if (_apsoPaused[i] == pso) {
          pso->Resume();
          break;
        }
      }
    }
  }
  _apsoPaused.clear();
};

// (a span from the plugin's start - RealTime.h: the timer's own seconds from the PC's start went in 1/16 s steps here,
// a 0.05 s stop lasting 0.037 or 0.074 - its end is kept in the timer's ticks too)
static DOUBLE Now(void) { return realtime::Now(); };

// --- Sam's lerp between the ticks, held smooth through a stop. Sam's is the real time since his timer's tick the last
// game tick came in x the accelerator: still - 0; on again - the stop's time in it, a whole tick at once in the first
// frame (the world leapt), then 1 till the next tick (the world stood). In a series of stops a tick apart - a piercing
// beam's hits - the world went in jerks, the owner's "Ы Ы Ы", 2026-10-22 (the view turned on smooth: the world jumped
// under it). From a stop till the next tick after it the lerp is ours: the game's time since the last tick as it ran,
// the stop's left out.
INDEX us_bTimeStopLerp = TRUE;
typedef void (CTimer::*CSetLerp)(FLOAT fLerp);
static CSetLerp _pSetLerp = NULL, _pSetLerp2 = NULL;
static BOOL _bLerpHooked = FALSE;
static BOOL _bHold = FALSE;             // the lerp ours: a stop since the last tick
static DOUBLE _dHeld = 0.0;             // game s since the last tick, as drawn
static DOUBLE _tmLerpCall = -1.0;       // real s of the last call
static TIME _tmTickSeen = -1.0f;        // the session's last processed tick at the last call
static FLOAT _fLerpOut = 0.0f;          // the lerp given last
static ULONG _ctHeld = 0;               // calls the lerp was ours in

class CTimerHook : public CTimer {
public:
  void P_SetLerp(FLOAT fLerp);
  void P_SetLerp2(FLOAT fLerp);
};

static FLOAT Held(FLOAT fLerp) {
  const DOUBLE tmNow = Now();
  const TIME tmTick = _pNetwork->ga_sesSessionState.ses_tmLastProcessedTick;
  const BOOL bNewTick = tmTick != _tmTickSeen;
  if (bNewTick) {
    _dHeld = 0.0;
  } else if (!_bHold) {
    _dHeld = _fLerpOut * _pTimer->TickQuantum;
  } else if (!_bStopped && _tmLerpCall >= 0.0) {
    _dHeld += (tmNow - _tmLerpCall) * (_fFactorBefore > STILL ? _fFactorBefore : 1.0f);
  }
  if (_bStopped) _bHold = TRUE;
  else if (bNewTick) _bHold = FALSE;
  _tmTickSeen = tmTick;
  _tmLerpCall = tmNow;
  if (_bHold && us_bTimeStopLerp) {
    fLerp = (FLOAT)Clamp(_dHeld / _pTimer->TickQuantum, 0.0, 1.0);
    _ctHeld++;
  }
  _fLerpOut = fLerp;
  return fLerp;
};

void CTimerHook::P_SetLerp(FLOAT fLerp) { (this->*_pSetLerp)(Held(fLerp)); };
void CTimerHook::P_SetLerp2(FLOAT fLerp) { (this->*_pSetLerp2)(_bHold && us_bTimeStopLerp ? _fLerpOut : fLerp); };

void Init(void) {
  _pSetLerp = &CTimer::SetLerp;
  _pSetLerp2 = &CTimer::SetLerp2;
  HFuncPatch hPatch = CreatePatch(_pSetLerp, &CTimerHook::P_SetLerp, "UltraSam: CTimer::SetLerp()");
  HFuncPatch hPatch2 = CreatePatch(_pSetLerp2, &CTimerHook::P_SetLerp2, "UltraSam: CTimer::SetLerp2()");
  _bLerpHooked = hPatch != NULL && hPatch->IsPatched() && hPatch2 != NULL && hPatch2->IsPatched();
  if (!_bLerpHooked) CPrintF(SB_TAG " time stops: couldn't hook CTimer::SetLerp - the world jumps after a stop\n");
};

static void Still(void) {
  if (_bStopped) return;
  _fFactorBefore = _pNetwork->ga_fGameRealTimeFactor;
  _pNetwork->ga_fGameRealTimeFactor = STILL;
  _bStopped = TRUE;
  _tmGameAt = _pTimer->CurrentTick();
  _tvStopStart = _pTimer->GetHighPrecisionTimer();
};

static void Stop(FLOAT fSeconds, const char *strWhat, BOOL bSounds) {
  if (!us_bTimeStop || fSeconds <= 0.0f || _bFrozen) return;
  // (a shorter one while a longer goes on: nothing)
  if (_bStopped && fSeconds <= _fLength) return;
  Still();
  if (bSounds && _apsoPaused.empty()) PauseSounds();
  _fLength = fSeconds;
  _tvEnd = _pTimer->GetHighPrecisionTimer() + CTimerValue((DOUBLE)fSeconds);
  _ctStops++;
  _strLast.PrintF("%s %.2f s", strWhat, fSeconds);
};

void TrueStop(FLOAT fSeconds) { Stop(fSeconds, "true stop", TRUE); };
void HitStop(FLOAT fSeconds) { Stop(fSeconds, "hit stop", FALSE); };

void Hold(BOOL bHold) {
  if (bHold == _bFrozen) return;
  if (!bHold) {
    Reset();
    return;
  }
  Still();
  if (_apsoPaused.empty()) PauseSounds();
  _bFrozen = TRUE;
  _fLength = 1e9f;
  _ctStops++;
  _strLast = "held (the level's end)";
};

BOOL Held(void) { return _bFrozen; };
BOOL LerpHeld(void) { return _bHold && us_bTimeStopLerp; };

void Reset(void) {
  _bFrozen = FALSE;
  if (!_bStopped) return;
  _pNetwork->ga_fGameRealTimeFactor = _fFactorBefore > STILL ? _fFactorBefore : 1.0f;
  _fShifted = (FLOAT)CTimerValue(_pTimer->GetHighPrecisionTimer() - _tvStopStart).GetSeconds();
  ResumeSounds();
  _bStopped = FALSE;
  _fLength = 0.0f;
  _fGameWent = _pTimer->CurrentTick() - _tmGameAt;
  _tmGameEnd = _pTimer->CurrentTick();
  _tmRealEnd = Now();
};

void OnFrame(void) {
  if (_bStopped && !_bFrozen && (_pTimer->GetHighPrecisionTimer() >= _tvEnd || !us_bTimeStop)) Reset();
};

BOOL Stopped(void) { return _bStopped; };

void OnStep(void) {
  if (us_iTimeStopSeries <= 0) return;
  us_iTimeStopSeries--;
  HitStop(0.05f);
};

static DOUBLE _tmLogStart = -1.0;

void OnRenderView(CAnyProjection3D &apr) {
  if (us_iTimeStopLog <= 0 || !apr.IsPerspective()) {
    _tmLogStart = -1.0;
    return;
  }
  us_iTimeStopLog--;
  if (_tmLogStart < 0.0) _tmLogStart = Now();
  const CPlacement3D &pl = apr->pr_ViewerPlacement;
  // (debugging: what Sam's lerp is made of - its timer's ticks, the session's, the real moments)
  const CTimerValue tvNow = _pTimer->GetHighPrecisionTimer();
  const CSessionState &ses = _pNetwork->ga_sesSessionState;
  US_LOG(SB_TAG " stop frame: %.4f real, %s, tick %.3f, lerp %.3f, lerped %.4f, heading %.3f, pitch %.3f, at %.3f %.3f; "
    "timer %.3f, on time %.4f, processed %.3f, head %.3f, since message %.4f\n", (FLOAT)(Now() - _tmLogStart),
    _bStopped ? "still" : "on", _pTimer->CurrentTick(), _pTimer->GetLerpFactor(), _pTimer->GetLerpedCurrentTick(),
    pl.pl_OrientationAngle(1), pl.pl_OrientationAngle(2), pl.pl_PositionVector(1), pl.pl_PositionVector(3),
    _pTimer->tm_RealTimeTimer, (FLOAT)(CTimerValue(tvNow - _pTimer->tm_tvLastTimeOnTime).GetSeconds() +
    _pTimer->tm_tmLastTickOnTime), ses.ses_tmLastProcessedTick, ses.ses_tmPredictionHeadTick,
    (FLOAT)CTimerValue(tvNow - ses.ses_tvMessageReceived).GetSeconds());
};

CTString Status(void) {
  return CTString(0, "time stops %s: %s, %u stops; last: %s, the game's time on %.2f s in it; since: %.2f s of the game's "
    "in %.2f real; %u sounds paused in it, %u paused now, %u of the player's on through it; it lasted %.3f s; the lerp "
    "held smooth %s (%s), %u frames ours",
    us_bTimeStop ? "on" : "off", _bStopped ? "still now" : "running", _ctStops, _strLast.str_String, _fGameWent,
    _pTimer->CurrentTick() - _tmGameEnd, (FLOAT)(Now() - _tmRealEnd), _ctSoundsPaused, (ULONG)_apsoPaused.size(),
    _ctSoundsThrough, _fShifted,
    us_bTimeStopLerp ? "on" : "off", _bLerpHooked ? "hooked" : "NOT hooked", _ctHeld);
};

}; // namespace
