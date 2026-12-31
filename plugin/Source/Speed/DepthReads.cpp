/* UltraSam - Sam's own depth reads without the stall. See DepthReads.h. */
#include "StdH.h"
#include "DepthReads.h"
#include "Perf.h"
#include "SBridge.h"

namespace depthreads {

INDEX us_bDepthAsync = TRUE;
INDEX us_bDepthCheck = FALSE;

// (GL's names, ours - the engine's headers have their own; its pixel buffers GL 2.1's, its fences 3.2's)
typedef unsigned int GLenum_;
typedef unsigned int GLuint_;
typedef int GLint_;
typedef int GLsizei_;
typedef struct __GLsync *GLsync_;
#define GL_DEPTH_COMPONENT_            0x1902
#define GL_FLOAT_                      0x1406
#define GL_PIXEL_PACK_BUFFER_          0x88EB
#define GL_STREAM_READ_                0x88E1
#define GL_READ_ONLY_                  0x88B8
#define GL_SYNC_GPU_COMMANDS_COMPLETE_ 0x9117
#define GL_ALREADY_SIGNALED_           0x911A
#define GL_CONDITION_SATISFIED_        0x911C
typedef void (WINAPI *CReadPixels)(GLint_, GLint_, GLsizei_, GLsizei_, GLenum_, GLenum_, void *);
typedef void (WINAPI *CBindBuffer)(GLenum_, GLuint_);
typedef void (WINAPI *CGenBuffers)(GLsizei_, GLuint_ *);
typedef void (WINAPI *CBufferData)(GLenum_, ptrdiff_t, const void *, GLenum_);
typedef void *(WINAPI *CMapBuffer)(GLenum_, GLenum_);
typedef unsigned char (WINAPI *CUnmapBuffer)(GLenum_);
typedef GLsync_ (WINAPI *CFenceSync)(GLenum_, unsigned int);
typedef GLenum_ (WINAPI *CClientWaitSync)(GLsync_, unsigned int, unsigned __int64);
typedef void (WINAPI *CDeleteSync)(GLsync_);

static CReadPixels _pReadPixels = NULL;
static CBindBuffer p_glBindBuffer = NULL;
static CGenBuffers p_glGenBuffers = NULL;
static CBufferData p_glBufferData = NULL;
static CMapBuffer p_glMapBuffer = NULL;
static CUnmapBuffer p_glUnmapBuffer = NULL;
static CFenceSync p_glFenceSync = NULL;
static CClientWaitSync p_glClientWaitSync = NULL;
static CDeleteSync p_glDeleteSync = NULL;

static BOOL _bPatched = FALSE;
static DWORD _ulMain = 0;

// the reads asked ahead: a page a view, its pixel buffer, its fence
static const int PAGES = 6;
static const int PER_PAGE = 128;
struct Page {
  GLuint_ uBuffer;
  GLsync_ sync;
  int ct;
  bool bClosed;
  ULONG ulClosed;   // the frame its fence was set
  int ax[PER_PAGE], ay[PER_PAGE];
};
static Page _apg[PAGES];
static int _iOpen = -1;
static HGLRC _hrc = NULL;
static bool _bTried = false, _bOk = false;

// the answers come: each place's depth, the frame it was asked in
static const int KNOWN = 256;
struct Known { int x, y; float f; ULONG ulFrame; };
static Known _akn[KNOWN];
static int _ctKnown = 0;
static const int NEAR_PX = 24;       // (a flare moves a few pixels a frame)
static const ULONG KEEP_FRAMES = 20;

static ULONG _ctAsked = 0, _ctServed = 0, _ctStalled = 0, _ctNew = 0, _ctAhead = 0, _ctCome = 0, _ctForced = 0;
static ULONG _ctRight = 0, _ctOff = 0, _ulFrameFrom = 0;
static double _dOffMax = 0.0;
static ULONG _ulPolled = 0xFFFFFFFF;

template<class T> static bool Load(T &pfn, const char *strName) {
  pfn = (T)wglGetProcAddress(strName);
  return pfn != NULL;
};

static void Forget(void) {
  _iOpen = -1;
  for (int i = 0; i < PAGES; i++) {
    _apg[i].uBuffer = 0;
    _apg[i].sync = NULL;
    _apg[i].ct = 0;
    _apg[i].bClosed = false;
  }
  _ctKnown = 0;
};

// (this context's pixel buffers - a new context, new ones: the old ones went with it)
static bool Ready(void) {
  const HGLRC hrc = wglGetCurrentContext();
  if (hrc == NULL) return false;
  if (hrc != _hrc) {
    _hrc = hrc;
    _bTried = _bOk = false;
    Forget();
  }
  if (_bTried) return _bOk;
  _bTried = true;
  if (!Load(p_glBindBuffer, "glBindBuffer") || !Load(p_glGenBuffers, "glGenBuffers") || !Load(p_glBufferData, "glBufferData")
    || !Load(p_glMapBuffer, "glMapBuffer") || !Load(p_glUnmapBuffer, "glUnmapBuffer")) return false;
  if (!Load(p_glFenceSync, "glFenceSync") || !Load(p_glClientWaitSync, "glClientWaitSync")
    || !Load(p_glDeleteSync, "glDeleteSync")) p_glFenceSync = NULL;
  for (int i = 0; i < PAGES; i++) {
    GLuint_ u = 0;
    p_glGenBuffers(1, &u);
    if (u == 0) return false;
    p_glBindBuffer(GL_PIXEL_PACK_BUFFER_, u);
    p_glBufferData(GL_PIXEL_PACK_BUFFER_, PER_PAGE * sizeof(float), NULL, GL_STREAM_READ_);
    _apg[i].uBuffer = u;
  }
  p_glBindBuffer(GL_PIXEL_PACK_BUFFER_, 0);
  _bOk = true;
  return true;
};

static void Remember(int x, int y, float f, ULONG ulFrame) {
  int iOldest = 0;
  for (int i = 0; i < _ctKnown; i++) {
    Known &kn = _akn[i];
    if (abs(kn.x - x) <= 1 && abs(kn.y - y) <= 1) {
      if (ulFrame >= kn.ulFrame) {
        kn.x = x;
        kn.y = y;
        kn.f = f;
        kn.ulFrame = ulFrame;
      }
      return;
    }
    if (kn.ulFrame < _akn[iOldest].ulFrame) iOldest = i;
  }
  Known &kn = _ctKnown < KNOWN ? _akn[_ctKnown++] : _akn[iOldest];
  kn.x = x;
  kn.y = y;
  kn.f = f;
  kn.ulFrame = ulFrame;
};

// (the freshest answer near a place: the nearest of the last frames')
static const Known *Nearest(int x, int y) {
  const ULONG ulNow = perf::Frame();
  const Known *pBest = NULL;
  int iBest = NEAR_PX * NEAR_PX + 1;
  for (int i = 0; i < _ctKnown; i++) {
    const Known &kn = _akn[i];
    if (ulNow - kn.ulFrame > KEEP_FRAMES) continue;
    const int d = (kn.x - x) * (kn.x - x) + (kn.y - y) * (kn.y - y);
    if (d < iBest || (d == iBest && pBest != NULL && kn.ulFrame > pBest->ulFrame)) {
      iBest = d;
      pBest = &kn;
    }
  }
  return pBest;
};

// a page's reads back: their answers known, the page free
static void ReadBack(Page &pg) {
  p_glBindBuffer(GL_PIXEL_PACK_BUFFER_, pg.uBuffer);
  const float *pf = (const float *)p_glMapBuffer(GL_PIXEL_PACK_BUFFER_, GL_READ_ONLY_);
  if (pf != NULL) {
    for (int i = 0; i < pg.ct; i++) Remember(pg.ax[i], pg.ay[i], pf[i], pg.ulClosed);
    _ctCome += pg.ct;
    p_glUnmapBuffer(GL_PIXEL_PACK_BUFFER_);
  }
  p_glBindBuffer(GL_PIXEL_PACK_BUFFER_, 0);
  if (pg.sync != NULL) p_glDeleteSync(pg.sync);
  pg.sync = NULL;
  pg.ct = 0;
  pg.bClosed = false;
};

static void Poll(void) {
  const ULONG ulNow = perf::Frame();
  for (int i = 0; i < PAGES; i++) {
    Page &pg = _apg[i];
    if (!pg.bClosed) continue;
    bool bPassed;
    if (pg.sync != NULL) {
      const GLenum_ e = p_glClientWaitSync(pg.sync, 0, 0);
      bPassed = e == GL_ALREADY_SIGNALED_ || e == GL_CONDITION_SATISFIED_;
    } else {
      bPassed = ulNow - pg.ulClosed >= 3;
    }
    // (a fence not passed for long: read back anyway, waiting for it once)
    if (!bPassed && ulNow - pg.ulClosed >= 30) {
      bPassed = true;
      _ctForced++;
    }
    if (bPassed) ReadBack(pg);
  }
};

static void Close(void) {
  if (_iOpen < 0) return;
  Page &pg = _apg[_iOpen];
  _iOpen = -1;
  if (pg.ct == 0) return;
  pg.bClosed = true;
  pg.ulClosed = perf::Frame();
  pg.sync = p_glFenceSync != NULL ? p_glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE_, 0) : NULL;
};

// (a place read ahead: into the open page's buffer - no wait)
static void Ask(int x, int y) {
  if (_iOpen < 0) {
    for (int i = 0; i < PAGES && _iOpen < 0; i++) {
      if (_apg[i].bClosed) continue;
      _iOpen = i;
      _apg[i].ct = 0;
    }
    if (_iOpen < 0) return;
  }
  Page &pg = _apg[_iOpen];
  for (int i = 0; i < pg.ct; i++) if (pg.ax[i] == x && pg.ay[i] == y) return;
  if (pg.ct >= PER_PAGE) return;
  p_glBindBuffer(GL_PIXEL_PACK_BUFFER_, pg.uBuffer);
  _pReadPixels(x, y, 1, 1, GL_DEPTH_COMPONENT_, GL_FLOAT_, (void *)(size_t)(pg.ct * sizeof(float)));
  p_glBindBuffer(GL_PIXEL_PACK_BUFFER_, 0);
  pg.ax[pg.ct] = x;
  pg.ay[pg.ct] = y;
  pg.ct++;
  _ctAhead++;
};

static void WINAPI P_ReadPixels(GLint_ x, GLint_ y, GLsizei_ w, GLsizei_ h, GLenum_ eFormat, GLenum_ eType, void *pv) {
  // (Sam's depth checks only - a pixel of depth as a float, from his thread; ours and everything else as it was)
  if (w != 1 || h != 1 || eFormat != GL_DEPTH_COMPONENT_ || eType != GL_FLOAT_ || pv == NULL
    || GetCurrentThreadId() != _ulMain) {
    _pReadPixels(x, y, w, h, eFormat, eType, pv);
    return;
  }
  _ctAsked++;
  if (!us_bDepthAsync || !Ready()) {
    _ctStalled++;
    _pReadPixels(x, y, w, h, eFormat, eType, pv);
    return;
  }
  const ULONG ulNow = perf::Frame();
  if (_ulPolled != ulNow) {
    _ulPolled = ulNow;
    Poll();
  }
  const Known *pkn = Nearest(x, y);
  const float fServed = pkn != NULL ? pkn->f : 0.0f;
  // (read ahead for the frames after)
  Ask(x, y);
  if (pkn == NULL) {
    // (none near it yet - a flare just come: read as Sam did, once)
    _ctStalled++;
    _ctNew++;
    _pReadPixels(x, y, w, h, eFormat, eType, pv);
    Remember(x, y, *(float *)pv, ulNow);
    return;
  }
  _ctServed++;
  if (us_bDepthCheck) {
    float fTrue = 0.0f;
    _pReadPixels(x, y, 1, 1, eFormat, eType, &fTrue);
    const double dOff = fabs((double)fTrue - (double)fServed);
    if (dOff <= 1e-4) _ctRight++;
    else _ctOff++;
    if (dOff > _dOffMax) _dOffMax = dOff;
  }
  *(float *)pv = fServed;
};

BOOL Init(void) {
  _ulMain = GetCurrentThreadId();
  HMODULE hGL = GetModuleHandleA("opengl32.dll");
  if (hGL == NULL) hGL = LoadLibraryA("opengl32.dll");
  _pReadPixels = hGL != NULL ? (CReadPixels)GetProcAddress(hGL, "glReadPixels") : NULL;
  if (_pReadPixels != NULL) {
    HFuncPatch hPatch = CreatePatch(_pReadPixels, &P_ReadPixels, "UltraSam: glReadPixels()");
    _bPatched = hPatch != NULL && hPatch->IsPatched();
  }
  if (!_bPatched) CPrintF(SB_TAG " depth reads: couldn't hook glReadPixels - Sam's flares read with the stall\n");
  return _bPatched;
};

void OnView(void) {
  if (!_bPatched || !_bOk || wglGetCurrentContext() != _hrc) return;
  Close();
  Poll();
};

void Reset(void) {
  _ctAsked = _ctServed = _ctStalled = _ctNew = _ctAhead = _ctCome = _ctForced = _ctRight = _ctOff = 0;
  _dOffMax = 0.0;
  _ulFrameFrom = perf::Frame();
};

CTString Status(void) {
  const double dFrames = (double)Max((ULONG)1, perf::Frame() - _ulFrameFrom);
  return CTString(0, "depth reads (Sam's lens flares) %s (hooked %s, GL buffers %s%s); since the reset: %lu asked (%.2f a frame), "
    "%lu answered without the stall, %lu with it (%.2f a frame; %lu just come), %lu read ahead, %lu come back (%lu waited "
    "for); check %s: %lu right, %lu off (most %.5f)", us_bDepthAsync ? "without the stall" : "Sam's own",
    _bPatched ? "yes" : "no", !_bTried ? "not yet" : _bOk ? "yes" : "no", _bOk && p_glFenceSync == NULL ? ", no fences" : "",
    _ctAsked, _ctAsked / dFrames, _ctServed, _ctStalled, _ctStalled / dFrames, _ctNew, _ctAhead, _ctCome, _ctForced,
    us_bDepthCheck ? "on" : "off", _ctRight, _ctOff, _dOffMax);
};

}; // namespace
