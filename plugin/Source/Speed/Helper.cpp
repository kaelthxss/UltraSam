/* UltraSam - helper threads for work of ours. See Helper.h. */
#include "StdH.h"
#include "Helper.h"
#include "Perf.h"
#include "SBridge.h"
#include <float.h>
#include <xmmintrin.h>

namespace helper {

struct Work {
  HANDLE hThread, hGo, hDone;
  DWORD ulThread;
  BOOL bTried;
  // (the job asked; the asker's floating point settings, taken at the ask)
  void (*pfnJob)(void *);
  void *pvJob;
  unsigned int uX87, uMxcsr;
  BOOL bBusy;
  ULONG ctJobs, ctHere, ctWaited;
  double dWaited, dWaitedMax;
};
static Work _aw[WORKER_COUNT];
static const char *const _astrWorker[WORKER_COUNT] = { "the effects'", "the gun's" };
static volatile LONG _bQuit = FALSE;

static DWORD WINAPI Thread(LPVOID pv) {
  Work &w = *(Work *)pv;
  for (;;) {
    WaitForSingleObject(w.hGo, INFINITE);
    if (_bQuit) break;
    // (x87's word alone - __control87_2's first; then SSE's register as it was)
    unsigned int uWas = 0;
    __control87_2(w.uX87, _MCW_PC | _MCW_RC | _MCW_EM | _MCW_IC, &uWas, NULL);
    _mm_setcsr(w.uMxcsr);
    w.pfnJob(w.pvJob);
    SetEvent(w.hDone);
  }
  return 0;
};

static BOOL Made(Work &w, Worker iw) {
  if (w.hThread != NULL) return TRUE;
  if (w.bTried) return FALSE;
  w.bTried = TRUE;
  w.hGo = CreateEventA(NULL, FALSE, FALSE, NULL);
  w.hDone = CreateEventA(NULL, FALSE, FALSE, NULL);
  if (w.hGo == NULL || w.hDone == NULL) return FALSE;
  w.hThread = CreateThread(NULL, 0, Thread, &w, 0, &w.ulThread);
  if (w.hThread == NULL) return FALSE;
  // (as eager as the thread it helps: not left waiting behind it)
  SetThreadPriority(w.hThread, GetThreadPriority(GetCurrentThread()));
  US_LOG(SB_TAG " helper thread %lu (%s work) made beside the main one\n", w.ulThread, _astrWorker[iw]);
  return TRUE;
};

void Start(void (*pfnJob)(void *), void *pvJob, Worker iw) {
  Work &w = _aw[iw];
  Join(iw);
  if (!Made(w, iw)) {
    w.ctHere++;
    pfnJob(pvJob);
    return;
  }
  w.pfnJob = pfnJob;
  w.pvJob = pvJob;
  __control87_2(0, 0, &w.uX87, NULL);
  w.uMxcsr = _mm_getcsr();
  w.bBusy = TRUE;
  w.ctJobs++;
  SetEvent(w.hGo);
};

double Join(Worker iw) {
  Work &w = _aw[iw];
  if (!w.bBusy) return 0.0;
  // (done already - most frames: its event set, taken without a wait)
  if (WaitForSingleObject(w.hDone, 0) == WAIT_OBJECT_0) {
    w.bBusy = FALSE;
    return 0.0;
  }
  const double d0 = perf::Now();
  WaitForSingleObject(w.hDone, INFINITE);
  w.bBusy = FALSE;
  const double d = perf::Now() - d0;
  w.ctWaited++;
  w.dWaited += d;
  if (d > w.dWaitedMax) w.dWaitedMax = d;
  return d;
};

BOOL Busy(Worker iw) { return _aw[iw].bBusy; };

void Shutdown(void) {
  for (INDEX i = 0; i < WORKER_COUNT; i++) Join((Worker)i);
  InterlockedExchange(&_bQuit, TRUE);
  for (INDEX i = 0; i < WORKER_COUNT; i++) {
    Work &w = _aw[i];
    if (w.hThread != NULL) {
      SetEvent(w.hGo);
      WaitForSingleObject(w.hThread, 1000);
      CloseHandle(w.hThread);
      w.hThread = NULL;
    }
    if (w.hGo != NULL) { CloseHandle(w.hGo); w.hGo = NULL; }
    if (w.hDone != NULL) { CloseHandle(w.hDone); w.hDone = NULL; }
  }
};

CTString Status(void) {
  CTString str = "helper threads:";
  for (INDEX i = 0; i < WORKER_COUNT; i++) {
    const Work &w = _aw[i];
    str += CTString(0, "%s %s %s: %u jobs, %u run here; waited for %u times (%.3f ms in all, max %.2f)", i > 0 ? ";" : "",
      _astrWorker[i], w.hThread != NULL ? "running" : w.bTried ? "NOT MADE" : "not needed yet", w.ctJobs, w.ctHere,
      w.ctWaited, w.dWaited * 1000.0, w.dWaitedMax * 1000.0);
  }
  return str;
};

}; // namespace
