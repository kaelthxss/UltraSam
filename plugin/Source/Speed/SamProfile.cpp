/* UltraSam - Sam's own profiler read. See SamProfile.h. */
#include "StdH.h"
#include "SamProfile.h"
// (its form's layout: the engine's own header - kept for the engine itself; its classes plain, its one global imported)
#define ENGINE_EXPORTS 1
#include <Engine/Base/Statistics_Internal.h>
#undef ENGINE_EXPORTS

namespace samprofile {

static const INDEX TIMERS = CStatForm::STI_COUNT;
static const INDEX COUNTERS = CStatForm::SCI_COUNT;
static const char *_astrTimer[TIMERS] = { "world transform", "world visibility", "world drawn", "models set up",
  "models drawn", "particles", "lens flares", "sound updated", "sound mixed", "its timer", "its main loop", "ray casts",
  "shadow maps updated", "effect textures", "texture binds", "graphics API", "buffers swapped" };

static __int64 _allLast[TIMERS], _allSum[TIMERS];
static double _adLastC[COUNTERS], _adSumC[COUNTERS];
static ULONG _ctFrames = 0, _ctResets = 0;
static BOOL _bSeen = FALSE;
// (the frame just ended's own: its timers' ticks, its counts)
static __int64 _allFrame[TIMERS];
static double _adFrameC[COUNTERS];

void OnFrame(void) {
  CStatForm &sf = _sfStats;
  if (sf.sf_astTimers.Count() < TIMERS || sf.sf_ascCounters.Count() < COUNTERS) return;
  BOOL bReset = FALSE;
  for (INDEX i = 0; i < TIMERS; i++) {
    const __int64 ll = sf.sf_astTimers[i].st_tvElapsed.tv_llValue;
    // (the game resets them - each frame, or when its stats are shown: taken whole then)
    const __int64 llFrame = ll < _allLast[i] ? ll : ll - _allLast[i];
    if (ll < _allLast[i]) bReset = TRUE;
    if (_bSeen) _allSum[i] += llFrame;
    _allFrame[i] = _bSeen ? llFrame : 0;
    _allLast[i] = ll;
  }
  for (INDEX i = 0; i < COUNTERS; i++) {
    const double d = sf.sf_ascCounters[i].sc_fCount;
    const double dFrame = d < _adLastC[i] ? d : d - _adLastC[i];
    if (_bSeen) _adSumC[i] += dFrame;
    _adFrameC[i] = _bSeen ? dFrame : 0.0;
    _adLastC[i] = d;
  }
  if (bReset) _ctResets++;
  if (_bSeen) _ctFrames++;
  _bSeen = TRUE;
};

void Last(FLOAT *af) {
  const double dPerMs = (double)_pTimer->tm_llPerformanceCounterFrequency / 1000.0;
  af[VISIBILITY] = (FLOAT)(_allFrame[CStatForm::STI_WORLDVISIBILITY] / dPerMs);
  af[WORLD] = (FLOAT)(_allFrame[CStatForm::STI_WORLDRENDERING] / dPerMs);
  af[MODELS] = (FLOAT)((_allFrame[CStatForm::STI_MODELSETUP] + _allFrame[CStatForm::STI_MODELRENDERING]) / dPerMs);
  af[API] = (FLOAT)(_allFrame[CStatForm::STI_GFXAPI] / dPerMs);
  af[BINDS] = (FLOAT)(_allFrame[CStatForm::STI_BINDTEXTURE] / dPerMs);
  af[SWAP] = (FLOAT)(_allFrame[CStatForm::STI_SWAPBUFFERS] / dPerMs);
  af[SECTORS] = (FLOAT)_adFrameC[CStatForm::SCI_SECTORS];
  af[POLYGONS] = (FLOAT)_adFrameC[CStatForm::SCI_POLYGONS];
  af[DETAIL] = (FLOAT)_adFrameC[CStatForm::SCI_DETAILPOLYGONS];
  af[TRIANGLES] = (FLOAT)_adFrameC[CStatForm::SCI_SCENE_TRIANGLES];
  af[MODELCOUNT] = (FLOAT)_adFrameC[CStatForm::SCI_MODELS];
  af[UPLOADS] = (FLOAT)_adFrameC[CStatForm::SCI_TEXTUREUPLOADS];
  af[UPLOADBYTES] = (FLOAT)_adFrameC[CStatForm::SCI_TEXTUREUPLOADBYTES];
  af[MAINLOOP] = (FLOAT)(_allFrame[CStatForm::STI_MAINLOOP] / dPerMs);
  af[RAYCASTS] = (FLOAT)(_allFrame[CStatForm::STI_RAYCAST] / dPerMs);
  af[SOUND] = (FLOAT)((_allFrame[CStatForm::STI_SOUNDUPDATE] + _allFrame[CStatForm::STI_SOUNDMIXING]) / dPerMs);
  af[TIMER] = (FLOAT)(_allFrame[CStatForm::STI_TIMER] / dPerMs);
};

void Reset(void) {
  for (INDEX i = 0; i < TIMERS; i++) _allSum[i] = 0;
  for (INDEX i = 0; i < COUNTERS; i++) _adSumC[i] = 0.0;
  _ctFrames = _ctResets = 0;
};

CTString Status(void) {
  if (_ctFrames == 0) return "sam's profile: no frames yet (us_PerfReset() starts it)";
  const double dPerMs = (double)_pTimer->tm_llPerformanceCounterFrequency / 1000.0;
  CTString str = CTString(0, "sam's profile (his _sfStats, a frame, ms; %u frames, reset %u times):", _ctFrames, _ctResets);
  for (INDEX i = 0; i < TIMERS; i++) {
    str += CTString(0, "%s %s %.3f", i == 0 ? "" : ",", _astrTimer[i], _allSum[i] / dPerMs / _ctFrames);
  }
  const CStatForm::StatCounterIndex aiShown[] = { CStatForm::SCI_SCENE_TRIANGLES, CStatForm::SCI_POLYGONS,
    CStatForm::SCI_MODELS, CStatForm::SCI_MODELSHADOWS, CStatForm::SCI_PARTICLES, CStatForm::SCI_DYNAMICSHADOWS,
    CStatForm::SCI_TEXTUREUPLOADS, CStatForm::SCI_TEXTUREUPLOADBYTES, CStatForm::SCI_SECTORS,
    CStatForm::SCI_DETAILPOLYGONS, CStatForm::SCI_SHADOWBINDS };
  const char *astrShown[] = { "triangles", "polygons", "models", "model shadows", "particles", "dynamic shadows",
    "texture uploads", "texture upload bytes", "sectors", "detail polygons", "shadow binds" };
  str += "; its counts a frame:";
  for (INDEX i = 0; i < (INDEX)ARRAYCOUNT(aiShown); i++) {
    str += CTString(0, "%s %s %.1f", i == 0 ? "" : ",", astrShown[i], _adSumC[aiShown[i]] / _ctFrames);
  }
  return str;
};

}; // namespace
