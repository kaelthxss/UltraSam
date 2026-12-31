/* UltraSam - the guard. See Strazh.h. */
#include "StdH.h"
#include "Strazh.h"
#include "Perf.h"
#include "SamProfile.h"
#include "VmDraw.h"
#include "OutOfBounds.h"
#include "Particles.h"
#include "Music.h"
#include "SBridge.h"
#include <psapi.h>
#include <stdio.h>
#include <time.h>
#include <vector>

namespace strazh {

INDEX us_bStrazh = TRUE;
static CTString _strVersion = "?";

void Init(const char *strVersion) { _strVersion = strVersion; };

static FILE *_pf = NULL;
static BOOL _bTried = FALSE, _bHead = FALSE;
static LARGE_INTEGER _liFreq = { 0 }, _liSecFrom = { 0 };
// (the second's)
static ULONG _ct = 0, _ctSam = 0, _ct33 = 0;
static double _dSum = 0.0, _dMax = 0.0, _dOurs = 0.0, _dHelper = 0.0, _dTicks = 0.0, _dWorld = 0.0, _dRest = 0.0;
static double _adItems[samprofile::ITEM_COUNT];
// (v2, 27.11: the tester's 3 fps were in Sam's ticks - a tick of 200-330 ms, the game in slow motion - and the file
// couldn't tell whose: the ticks laid out) our tick hook's, the ticks; the game's time and our modules at the second's start
static double _dTickHook = 0.0;
static ULONG _ctTicks = 0;
static FLOAT _tmGameFrom = -1.0f;
static double _adTickSubFrom[perf::TS_COUNT], _adTickSubFrame[perf::TS_COUNT];
static FLOAT3D _vEyes(0, 0, 0);
static BOOL _bEyes = FALSE;
// (frames over 100 ms written, this minute's - at most 30 a minute)
static ULONG _ctSpikes = 0, _ctSpikesMinute = 0;
static LARGE_INTEGER _liMinuteFrom = { 0 };

static CTString PathOf(INDEX i) {
  if (i == 0) return _fnmApplicationPath + CTString("Mods\\UltraSam\\Strazh.txt");
  return _fnmApplicationPath + CTString(0, "Mods\\UltraSam\\Strazh_%d.txt", i);
};

static CTString Clock(BOOL bMs) {
  SYSTEMTIME st;
  GetLocalTime(&st);
  if (bMs) return CTString(0, "%02d:%02d:%02d.%03d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
  return CTString(0, "%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
};

static BOOL Open(void) {
  if (_pf != NULL) return TRUE;
  if (_bTried) return FALSE;
  _bTried = TRUE;
  // (the sessions before turned over: _1 -> _2, the last -> _1)
  MoveFileExA(PathOf(1).str_String, PathOf(2).str_String, MOVEFILE_REPLACE_EXISTING);
  MoveFileExA(PathOf(0).str_String, PathOf(1).str_String, MOVEFILE_REPLACE_EXISTING);
  _pf = fopen(PathOf(0).str_String, "w");
  return _pf != NULL;
};

static void Line(const CTString &str) {
  if (_pf == NULL) return;
  fputs(str.str_String, _pf);
  fputs("\n", _pf);
};

static CTString CpuName(void) {
  char ach[128] = "?";
  DWORD dwSize = sizeof(ach);
  HKEY hk = NULL;
  if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &hk) == ERROR_SUCCESS) {
    if (RegQueryValueExA(hk, "ProcessorNameString", NULL, NULL, (LPBYTE)ach, &dwSize) != ERROR_SUCCESS) strcpy(ach, "?");
    RegCloseKey(hk);
  }
  ach[sizeof(ach) - 1] = 0;
  CTString str = ach;
  str.TrimSpacesLeft();
  str.TrimSpacesRight();
  return str;
};

static CTString Sym(const char *strName, BOOL bFloat) {
  if (bFloat) return CTString(0, "%s %g", strName, _pShell->GetFLOAT(strName));
  return CTString(0, "%s %d", strName, _pShell->GetINDEX(strName));
};

static void Head(CDrawPort *pdp) {
  if (_bHead || _pf == NULL || !vmdraw::Ready()) return;
  _bHead = TRUE;
  time_t t = time(NULL);
  char achDate[32];
  strftime(achDate, sizeof(achDate), "%Y-%m-%d %H:%M:%S", localtime(&t));
  SYSTEM_INFO si;
  GetSystemInfo(&si);
  MEMORYSTATUSEX ms;
  ms.dwLength = sizeof(ms);
  GlobalMemoryStatusEx(&ms);
  Line(CTString(0, "UltraSam %s - the guard (strazh): what each second of play cost on this PC. Started %s.",
    _strVersion.str_String, achDate));
  Line(CTString(0, "CPU: %s, %lu threads; memory %.1f GB (%.1f GB free)", CpuName().str_String, si.dwNumberOfProcessors,
    ms.ullTotalPhys / 1073741824.0, ms.ullAvailPhys / 1073741824.0));
  Line(CTString(0, "Graphics: %s | %s | GL %s; video memory (%s): %d MB free, %d MB in all (-1: not told)",
    vmdraw::GLName(0), vmdraw::GLName(1), vmdraw::GLName(2), vmdraw::VideoMemoryQuery(), vmdraw::VideoMemoryMB(false),
    vmdraw::VideoMemoryMB(true)));
  CTString strSam = CTString(0, "Screen %dx%d; Sam: ", pdp != NULL ? pdp->GetWidth() : -1, pdp != NULL ? pdp->GetHeight() : -1);
  static const char *astrI[] = { "sam_iWindowMode", "sam_iGfxAPI", "sam_iMaxFPSActive", "gap_iSwapInterval", "gap_iTextureFiltering",
    "gap_iTextureAnisotropy", "gap_iOptimizeDepthReads", "gap_iUseTextureUnits", "shd_iStaticSize", "shd_bFineQuality",
    "shd_bCacheAll", "shd_iAllowDynamic", "mdl_iShadowQuality", "mdl_iLODDisappear", "wld_iDetailRemovingBias",
    "wld_bRenderMirrors" };
  static const char *astrF[] = { "shd_fCacheSize", "shd_tmFlushDelay", "mdl_fLODMul" };
  for (INDEX i = 0; i < (INDEX)ARRAYCOUNT(astrI); i++) {
    if (i > 0) strSam += ", ";
    strSam += Sym(astrI[i], FALSE);
  }
  for (INDEX i = 0; i < (INDEX)ARRAYCOUNT(astrF); i++) {
    strSam += ", ";
    strSam += Sym(astrF[i], TRUE);
  }
  Line(strSam);
  Line(CTString(0, "Ours: us_bEffectsThread %d, us_iOobMode %d", particles::us_bEffectsThread, oob::us_iOobMode));
  Line("Each line: a second of play - its frames (fps; the frame's mean, the slowest, those over 33 ms), ours on Sam's "
    "thread (+ the helper thread's, not his), Sam's (his ticks + the frame shown: the wait for the graphics card is in "
    "it; his world drawn; his rest), his world's own breakdown (visibility, polygons drawn, models, his GL calls, "
    "texture binds, the buffers swapped - ms a frame), what's in view a frame (sectors, polygons + detail ones, "
    "triangles, models, textures uploaded), the eyes (x y z - in a sector or none), the graphics card's free memory, his "
    "shadow maps cached, the game's memory. 'slow frame': one over 100 ms.");
  fflush(_pf);
};

void NoteView(CAnyProjection3D &apr) {
  _vEyes = apr->pr_ViewerPlacement.pl_PositionVector;
  _bEyes = TRUE;
};

// (an event of its own, as it happened - at most 40 a session: a line each would flood the file if one repeats)
static ULONG _ctNotes = 0;
void Note(const CTString &str) {
  if (!us_bStrazh || !Open()) return;
  if (_ctNotes >= 40) return;
  _ctNotes++;
  Line(CTString(0, "%s %s%s", Clock(TRUE).str_String, str.str_String, _ctNotes == 40 ? " (the last such line written)" : ""));
  fflush(_pf);
};

void OnWorldLoad(const CTFileName &fnm) {
  if (!us_bStrazh || !Open()) return;
  Line(CTString(0, "%s --- %s", Clock(FALSE).str_String, fnm.FileName().str_String));
  fflush(_pf);
};

static void Reset(void) {
  _ct = _ctSam = _ct33 = 0;
  _dSum = _dMax = _dOurs = _dHelper = _dTicks = _dWorld = _dRest = 0.0;
  for (INDEX i = 0; i < samprofile::ITEM_COUNT; i++) _adItems[i] = 0.0;
  _dTickHook = 0.0;
  _ctTicks = 0;
  const double *ad = perf::TickSubsAll();
  for (INDEX i = 0; i < perf::TS_COUNT; i++) _adTickSubFrom[i] = ad[i];
  _tmGameFrom = _pTimer != NULL ? _pTimer->CurrentTick() : -1.0f;
};

// (our tick hook's dearest modules since from: "name ms, name ms, name ms" - a tick's, over ct ticks)
static CTString Dearest(const double *adFrom, ULONG ct) {
  const double *ad = perf::TickSubsAll();
  INDEX ai[3] = { -1, -1, -1 };
  for (INDEX i = 0; i < perf::TS_COUNT; i++) {
    const double d = ad[i] - adFrom[i];
    for (INDEX k = 0; k < 3; k++) {
      if (ai[k] < 0 || d > ad[ai[k]] - adFrom[ai[k]]) {
        for (INDEX m = 2; m > k; m--) ai[m] = ai[m - 1];
        ai[k] = i;
        break;
      }
    }
  }
  CTString str;
  for (INDEX k = 0; k < 3; k++) {
    if (ai[k] < 0) continue;
    const double d = (ad[ai[k]] - adFrom[ai[k]]) * 1000.0 / Max(ct, (ULONG)1);
    str += CTString(0, "%s%s %.2f", k > 0 ? ", " : "", perf::TickSubName(ai[k]), d);
  }
  return str;
};

// (the world's entities, its movable ones)
static void Entities(CWorld *pwo, INDEX &ct, INDEX &ctMovable) {
  ct = ctMovable = 0;
  if (pwo == NULL) return;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    ct++;
    if (iten->en_ulPhysicsFlags & EPF_MOVABLE) ctMovable++;
  }
};

static ULONG ShadowMaps(void) {
  ULONG ct = 0;
  if (_pGfx != NULL) {
    FOREACHINLIST(CShadowMap, sm_lnInGfx, _pGfx->gl_lhCachedShadows, itsm) ct++;
  }
  return ct;
};

static ULONG OwnMB(void) {
  typedef BOOL (WINAPI *CGetPmi)(HANDLE, PROCESS_MEMORY_COUNTERS *, DWORD);
  static CGetPmi pGetPmi = (CGetPmi)GetProcAddress(GetModuleHandleA("kernel32.dll"), "K32GetProcessMemoryInfo");
  PROCESS_MEMORY_COUNTERS_EX pmc;
  memset(&pmc, 0, sizeof(pmc));
  if (pGetPmi != NULL) pGetPmi(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pmc, sizeof(pmc));
  return (ULONG)(pmc.PrivateUsage >> 20);
};

// (v2) the second's ticks: how many and the game's time they made (1 s: on time; less - Sam's slowed it down, his ticks
// not keeping up), a tick's Sam's main loop (his entities' logic, ours in it), his rays, the sound, his timer, ours and our
// dearest modules; the world's entities, the enemies fighting the player
static CTString Ticks(CWorld *pwo) {
  const ULONG ct = Max(_ctTicks, (ULONG)1);
  const double kT = 1.0 / ct;
  const FLOAT tmGame = _pTimer != NULL && _tmGameFrom >= 0.0f ? _pTimer->CurrentTick() - _tmGameFrom : -1.0f;
  INDEX ctEnt = 0, ctMov = 0;
  Entities(pwo, ctEnt, ctMov);
  return CTString(0, " | ticks %lu (game %.2f s) a tick: Sam's main loop %.2f, rays %.2f, sound %.2f, timer %.2f, ours %.2f "
    "(%s) | entities %d (%d movable), fighting %d", _ctTicks, tmGame, _adItems[samprofile::MAINLOOP] * kT,
    _adItems[samprofile::RAYCASTS] * kT, _adItems[samprofile::SOUND] * kT, _adItems[samprofile::TIMER] * kT,
    _dTickHook * 1000.0 * kT, Dearest(_adTickSubFrom, ct).str_String, ctEnt, ctMov, music::FussNow());
};

// (v2) the world's entities by class, the most of them first - all, then the movable (each 10 s of play: what piles up)
struct ClassCount { CEntityClass *pec; INDEX ct, ctMovable; };
static ULONG _ctSeconds = 0;
static CTString Census(CWorld *pwo) {
  if (pwo == NULL) return "";
  std::vector<ClassCount> acc;
  INDEX ct = 0, ctMov = 0;
  FOREACHINDYNAMICCONTAINER(pwo->wo_cenEntities, CEntity, iten) {
    CEntityClass *pec = iten->GetClass();
    const BOOL bMov = (iten->en_ulPhysicsFlags & EPF_MOVABLE) != 0;
    ct++;
    if (bMov) ctMov++;
    size_t i = 0;
    while (i < acc.size() && acc[i].pec != pec) i++;
    if (i == acc.size()) {
      ClassCount cc = { pec, 0, 0 };
      acc.push_back(cc);
    }
    acc[i].ct++;
    if (bMov) acc[i].ctMovable++;
  }
  CTString str = CTString(0, "%s census: %d entities, %d movable; the most:", Clock(FALSE).str_String, ct, ctMov);
  for (INDEX iPass = 0; iPass < 2; iPass++) {
    if (iPass == 1) str += "; movable:";
    std::vector<BOOL> abTaken(acc.size(), FALSE);
    for (INDEX k = 0; k < (iPass == 0 ? 8 : 6); k++) {
      INDEX iBest = -1;
      for (size_t i = 0; i < acc.size(); i++) {
        const INDEX c = iPass == 0 ? acc[i].ct : acc[i].ctMovable;
        if (abTaken[i] || c <= 0) continue;
        if (iBest < 0 || c > (iPass == 0 ? acc[iBest].ct : acc[iBest].ctMovable)) iBest = (INDEX)i;
      }
      if (iBest < 0) break;
      abTaken[iBest] = TRUE;
      const char *strName = acc[iBest].pec != NULL && acc[iBest].pec->ec_pdecDLLClass != NULL ?
        acc[iBest].pec->ec_pdecDLLClass->dec_strName : "?";
      str += CTString(0, "%s %s %d", k > 0 ? "," : "", strName, iPass == 0 ? acc[iBest].ct : acc[iBest].ctMovable);
    }
  }
  return str;
};

static void Second(void) {
  const double k = 1000.0 / _ct, kS = _ctSam > 0 ? 1000.0 / _ctSam : 0.0, kI = 1.0 / _ct;
  CWorld *pwo = IWorld::GetWorld();
  const INDEX iIn = oob::EyesIn();
  Line(CTString(0, "%s %s | %.0f fps, frame %.2f ms, slowest %.1f, %u over 33 | ours %.2f + helper %.2f | sam: ticks+shown "
    "%.2f, world %.2f, rest %.2f | world: vis %.2f polys %.2f models %.2f gl %.2f binds %.2f swap %.2f | view: sectors %.0f "
    "polys %.0f+%.0f tris %.0f models %.0f uploads %.1f (%.0f KB) | eyes %.0f %.0f %.0f %s | vram free %d MB | shadow "
    "maps %lu | mem %lu MB", Clock(FALSE).str_String,
    pwo != NULL ? pwo->wo_fnmFileName.FileName().str_String : "-", _ct / Max(_dSum, 0.001), _dSum * k, _dMax * 1000.0,
    _ct33, _dOurs * k, _dHelper * k, _dTicks * kS, _dWorld * kS, _dRest * kS,
    _adItems[samprofile::VISIBILITY] * kI, _adItems[samprofile::WORLD] * kI, _adItems[samprofile::MODELS] * kI,
    _adItems[samprofile::API] * kI, _adItems[samprofile::BINDS] * kI, _adItems[samprofile::SWAP] * kI,
    _adItems[samprofile::SECTORS] * kI, _adItems[samprofile::POLYGONS] * kI, _adItems[samprofile::DETAIL] * kI,
    _adItems[samprofile::TRIANGLES] * kI, _adItems[samprofile::MODELCOUNT] * kI, _adItems[samprofile::UPLOADS] * kI,
    _adItems[samprofile::UPLOADBYTES] * kI / 1024.0, _vEyes(1), _vEyes(2), _vEyes(3),
    !_bEyes ? "-" : iIn == 0 ? "none" : iIn > 0 ? "sector" : "-", vmdraw::VideoMemoryMB(false), ShadowMaps(), OwnMB()) +
    Ticks(pwo));
  if (_ctSeconds++ % 10 == 0) Line(Census(pwo));
  fflush(_pf);
};

void OnFrame(CDrawPort *pdp) {
  if (!us_bStrazh) return;
  LARGE_INTEGER li;
  QueryPerformanceCounter(&li);
  if (_liFreq.QuadPart == 0) {
    QueryPerformanceFrequency(&_liFreq);
    _liSecFrom = _liMinuteFrom = li;
  }
  const BOOL bPlay = GetGameAPI()->IsGameOn() && !GetGameAPI()->IsMenuOn() && !_pNetwork->IsPaused();
  if (bPlay && Open()) {
    Head(pdp);
    const perf::LastParts &lp = perf::Last();
    _ct++;
    _dSum += lp.dFrame;
    if (lp.dFrame > _dMax) _dMax = lp.dFrame;
    if (lp.dFrame > 1.0 / 30.0) _ct33++;
    _dOurs += lp.dOurs;
    _dHelper += lp.dHelper;
    _dTickHook += lp.dTickHook;
    _ctTicks += lp.ctTicks;
    if (lp.bSam) {
      _ctSam++;
      _dTicks += lp.dTicks;
      _dWorld += lp.dWorld;
      _dRest += lp.dRest;
    }
    FLOAT af[samprofile::ITEM_COUNT];
    samprofile::Last(af);
    for (INDEX i = 0; i < samprofile::ITEM_COUNT; i++) _adItems[i] += af[i];
    // (a frame over 100 ms: its own line, 30 a minute at most)
    if (li.QuadPart - _liMinuteFrom.QuadPart >= _liFreq.QuadPart * 60) {
      _liMinuteFrom = li;
      _ctSpikesMinute = 0;
    }
    if (lp.dFrame > 0.1 && _ctSpikesMinute < 30) {
      _ctSpikesMinute++;
      _ctSpikes++;
      Line(CTString(0, "%s slow frame %.0f ms: ours %.1f, sam: ticks+shown %.1f, world %.1f, rest %.1f; world: vis %.1f "
        "polys %.1f models %.1f gl %.1f binds %.1f swap %.1f; sectors %.0f, uploads %.0f (%.0f KB)", Clock(TRUE).str_String,
        lp.dFrame * 1000.0, lp.dOurs * 1000.0, lp.bSam ? lp.dTicks * 1000.0 : -1.0, lp.bSam ? lp.dWorld * 1000.0 : -1.0,
        lp.bSam ? lp.dRest * 1000.0 : -1.0, af[samprofile::VISIBILITY], af[samprofile::WORLD], af[samprofile::MODELS],
        af[samprofile::API], af[samprofile::BINDS], af[samprofile::SWAP], af[samprofile::SECTORS], af[samprofile::UPLOADS],
        af[samprofile::UPLOADBYTES] / 1024.0) +
        CTString(0, " | its ticks %lu: Sam's main loop %.1f, rays %.1f, sound %.1f, timer %.1f, ours %.1f (%s)", lp.ctTicks,
        af[samprofile::MAINLOOP], af[samprofile::RAYCASTS], af[samprofile::SOUND], af[samprofile::TIMER],
        lp.dTickHook * 1000.0, Dearest(_adTickSubFrame, 1).str_String));
    }
    // (this frame's modules' start for the next: a slow one's own)
    {
      const double *ad = perf::TickSubsAll();
      for (INDEX i = 0; i < perf::TS_COUNT; i++) _adTickSubFrame[i] = ad[i];
    }
  }
  if (li.QuadPart - _liSecFrom.QuadPart >= _liFreq.QuadPart) {
    _liSecFrom = li;
    if (_ct > 0 && _pf != NULL) Second();
    Reset();
  }
};

void Shutdown(void) {
  if (_pf != NULL) {
    Line(CTString(0, "%s --- the game closed (%lu slow frames written)", Clock(FALSE).str_String, _ctSpikes));
    fclose(_pf);
    _pf = NULL;
  }
};

}; // namespace
