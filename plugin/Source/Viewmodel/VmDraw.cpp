/* UltraSam - the viewmodel's raw OpenGL. See VmDraw.h. No engine headers here. */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include <stddef.h>
#include <string.h>

#include "VmDraw.h"

#pragma comment(lib, "opengl32.lib")

namespace vmdraw {

// OpenGL past 1.1 (opengl32.lib exports only 1.1)
#define GL_TEXTURE0_            0x84C0
#define GL_TEXTURE1_            0x84C1
#define GL_ACTIVE_TEXTURE_      0x84E0
#define GL_CLIENT_ACTIVE_TEXTURE_ 0x84E1
#define GL_CURRENT_PROGRAM_     0x8B8D
#define GL_CLAMP_TO_EDGE_       0x812F
// (GL 1.3's texture combiners: Unity's Particles/Multiply (Double) - twice the colour, then towards 0.5 by the alpha)
#define GL_COMBINE_             0x8570
#define GL_COMBINE_RGB_         0x8571
#define GL_COMBINE_ALPHA_       0x8572
#define GL_RGB_SCALE_           0x8573
#define GL_INTERPOLATE_         0x8575
#define GL_CONSTANT_            0x8576
#define GL_PRIMARY_COLOR_       0x8577
#define GL_PREVIOUS_            0x8578
#define GL_SOURCE0_RGB_         0x8580
#define GL_SOURCE1_RGB_         0x8581
#define GL_SOURCE2_RGB_         0x8582
#define GL_SOURCE0_ALPHA_       0x8588
#define GL_SOURCE1_ALPHA_       0x8589
#define GL_OPERAND0_RGB_        0x8590
#define GL_OPERAND1_RGB_        0x8591
#define GL_OPERAND2_RGB_        0x8592
#define GL_OPERAND0_ALPHA_      0x8598
#define GL_OPERAND1_ALPHA_      0x8599
#define GL_ARRAY_BUFFER_        0x8892
#define GL_ELEMENT_ARRAY_BUFFER_ 0x8893
#define GL_ARRAY_BUFFER_BINDING_ 0x8894
#define GL_ELEMENT_ARRAY_BUFFER_BINDING_ 0x8895

typedef void (APIENTRY *PFN_ActiveTexture)(GLenum);
typedef void (APIENTRY *PFN_ClientActiveTexture)(GLenum);
typedef void (APIENTRY *PFN_UseProgram)(GLuint);
typedef void (APIENTRY *PFN_BindBuffer)(GLenum, GLuint);
static PFN_ActiveTexture p_glActiveTexture = NULL;
static PFN_ClientActiveTexture p_glClientActiveTexture = NULL;
static PFN_UseProgram p_glUseProgram = NULL;
static PFN_BindBuffer p_glBindBuffer = NULL;

// (a pass begun inside one - an End forgotten: Sam's GL state left ours, his 2D text and pictures broken - healed, counted)
static bool _bInPass = false;
static unsigned int _ctUnpaired = 0;
unsigned int Unpaired(void) { return _ctUnpaired; };

static GLint _iSavedProgram = 0, _iSavedActiveTex = 0, _iSavedClientTex = 0, _iSavedArrayBuf = 0, _iSavedElemBuf = 0;

template<class T> static bool Load(T &pfn, const char *strName) {
  pfn = (T)wglGetProcAddress(strName);
  return pfn != NULL;
};

bool Ready(void) {
  if (wglGetCurrentContext() == NULL) return false;
  if (p_glActiveTexture != NULL) return true;
  bool b = Load(p_glActiveTexture, "glActiveTexture") && Load(p_glClientActiveTexture, "glClientActiveTexture");
  Load(p_glUseProgram, "glUseProgram");
  Load(p_glBindBuffer, "glBindBuffer");
  if (!b) p_glActiveTexture = NULL;
  return b;
};

const char *GLName(int iWhich) {
  if (wglGetCurrentContext() == NULL) return "";
  const GLubyte *p = glGetString(iWhich == 0 ? GL_VENDOR : iWhich == 1 ? GL_RENDERER : GL_VERSION);
  return p != NULL ? (const char *)p : "";
};

// (AMD's free texture memory, NVIDIA's current available - each its own GL extension, in KB)
#define GL_TEXTURE_FREE_MEMORY_ATI_                       0x87FC
#define GL_GPU_MEMORY_INFO_TOTAL_AVAILABLE_MEMORY_NVX_    0x9048
#define GL_GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX_  0x9049
static int _iMemQuery = -1;   // 0 none, 1 GL_ATI_meminfo, 2 GL_NVX_gpu_memory_info

static void FindMemQuery(void) {
  if (_iMemQuery >= 0 || wglGetCurrentContext() == NULL) return;
  const char *str = (const char *)glGetString(GL_EXTENSIONS);
  _iMemQuery = str == NULL ? 0 : strstr(str, "GL_NVX_gpu_memory_info") != NULL ? 2 : strstr(str, "GL_ATI_meminfo") != NULL ? 1 : 0;
};

const char *VideoMemoryQuery(void) {
  FindMemQuery();
  return _iMemQuery == 2 ? "GL_NVX_gpu_memory_info" : _iMemQuery == 1 ? "GL_ATI_meminfo" : "none";
};

int VideoMemoryMB(bool bTotal) {
  if (wglGetCurrentContext() == NULL) return -1;
  FindMemQuery();
  GLint ai[4] = { 0, 0, 0, 0 };
  if (_iMemQuery == 1 && !bTotal) glGetIntegerv(GL_TEXTURE_FREE_MEMORY_ATI_, ai);
  else if (_iMemQuery == 2) glGetIntegerv(bTotal ? GL_GPU_MEMORY_INFO_TOTAL_AVAILABLE_MEMORY_NVX_ : GL_GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX_, ai);
  else return -1;
  while (glGetError() != GL_NO_ERROR) {}
  return ai[0] / 1024;
};

void Begin(void) {
  if (_bInPass) {
    _ctUnpaired++;
    End();
  }
  _bInPass = true;
  glGetIntegerv(GL_ACTIVE_TEXTURE_, &_iSavedActiveTex);
  glGetIntegerv(GL_CLIENT_ACTIVE_TEXTURE_, &_iSavedClientTex);
  if (p_glUseProgram != NULL) glGetIntegerv(GL_CURRENT_PROGRAM_, &_iSavedProgram);
  if (p_glBindBuffer != NULL) {
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING_, &_iSavedArrayBuf);
    glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING_, &_iSavedElemBuf);
  }
  // (the second unit's enables are kept by the attribute stack with it active)
  p_glActiveTexture(GL_TEXTURE1_);
  glPushAttrib(GL_ALL_ATTRIB_BITS);
  glDisable(GL_TEXTURE_2D);
  p_glActiveTexture(GL_TEXTURE0_);
  glPushAttrib(GL_ALL_ATTRIB_BITS);
  glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);
  glMatrixMode(GL_TEXTURE);    glPushMatrix(); glLoadIdentity();
  glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
  glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();
  if (p_glUseProgram != NULL) p_glUseProgram(0);
  if (p_glBindBuffer != NULL) {
    p_glBindBuffer(GL_ARRAY_BUFFER_, 0);
    p_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER_, 0);
  }
  p_glClientActiveTexture(GL_TEXTURE0_);
  glDisable(GL_FOG);
  glDisable(GL_LIGHTING);
  glDisable(GL_BLEND);
  glDisable(GL_ALPHA_TEST);
  glDisable(GL_CULL_FACE);
  glDisable(GL_SCISSOR_TEST);
  glDisable(GL_STENCIL_TEST);
  glDisable(GL_CLIP_PLANE0);
  glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
};

void End(void) {
  if (!_bInPass) {
    _ctUnpaired++;
    return;
  }
  _bInPass = false;
  glMatrixMode(GL_TEXTURE);    glPopMatrix();
  glMatrixMode(GL_PROJECTION); glPopMatrix();
  glMatrixMode(GL_MODELVIEW);  glPopMatrix();
  glPopClientAttrib();
  glPopAttrib();
  p_glActiveTexture(GL_TEXTURE1_);
  glPopAttrib();
  p_glActiveTexture((GLenum)_iSavedActiveTex);
  p_glClientActiveTexture((GLenum)_iSavedClientTex);
  if (p_glUseProgram != NULL) p_glUseProgram((GLuint)_iSavedProgram);
  if (p_glBindBuffer != NULL) {
    p_glBindBuffer(GL_ARRAY_BUFFER_, (GLuint)_iSavedArrayBuf);
    p_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER_, (GLuint)_iSavedElemBuf);
  }
};

void GetViewport(int aiViewport[4]) {
  GLint ai[4];
  glGetIntegerv(GL_VIEWPORT, ai);
  for (int i = 0; i < 4; i++) aiViewport[i] = ai[i];
};

// the gun's depth: the first sliver of the buffer (Sam's own gun's way - its DepthBufferFar 0.1), the world's kept whole
static double _adRange[2] = { 0.0, 1.0 };
void GunDepth(bool bOn) {
  _adRange[1] = bOn ? 0.02 : 1.0;
};

void ClearDepth(void) {
  GLint ai[4];
  glGetIntegerv(GL_VIEWPORT, ai);
  glEnable(GL_SCISSOR_TEST);
  glScissor(ai[0], ai[1], ai[2], ai[3]);
  glDepthMask(GL_TRUE);
  glClearDepth(1.0);
  glClear(GL_DEPTH_BUFFER_BIT);
  glDisable(GL_SCISSOR_TEST);
};

static GLuint _auTex[1024];   // (64 ran out: seven viewmodels, the HUD's icons, the effects - the cannon's and the flamer's icons not made, 2026-10-20)
static unsigned long _ulGeneration = 1;
static int _ctTex = 0;
static HGLRC _hrcTextures = NULL;   // the context our textures were made in

bool SameContext(void) {
  return _hrcTextures != NULL && _hrcTextures == wglGetCurrentContext();
};

unsigned int MakeTexture(int w, int h, const void *pRGBA, bool bSharp) {
  if (_ctTex >= (int)(sizeof(_auTex) / sizeof(_auTex[0]))) return 0;
  GLuint u = 0;
  glGenTextures(1, &u);
  if (u == 0) return 0;
  glBindTexture(GL_TEXTURE_2D, u);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, bSharp ? GL_NEAREST : GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, bSharp ? GL_NEAREST : GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
  glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pRGBA);
  _auTex[_ctTex++] = u;
  _hrcTextures = wglGetCurrentContext();
  return u;
};

static unsigned long _ctDraws = 0;
unsigned long Draws(void) { return _ctDraws; };

void Draw(const float *afProjection, unsigned int uTexture, const float *afPos, const float *afUV,
  const unsigned char *aubColor, int ctVerts, const unsigned int *auIdx, int ctIdx, int iMode) {
  _ctDraws++;
  glMatrixMode(GL_PROJECTION);
  glLoadMatrixf(afProjection);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  // (6: added by its alpha as 3, but behind what's before it - a glow inside the gun's own parts; 7: blended by its
  // alpha as 4, but behind what's before it - a sprite on the gun, Unity's Sprites-Default: ZTest LEqual, ZWrite Off)
  if (iMode >= 2 && iMode != 6 && iMode != 7) glDisable(GL_DEPTH_TEST); else glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glDepthRange(_adRange[0], _adRange[1]);
  if (iMode >= 1) {
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    if (iMode == 3 || iMode == 6) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    else if (iMode == 4 || iMode == 7) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    else glBlendFunc(GL_ONE, GL_ONE);
  } else {
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
  }
  if (uTexture != 0) {
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, uTexture);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  } else {
    glDisable(GL_TEXTURE_2D);
  }
  glEnableClientState(GL_VERTEX_ARRAY);
  glVertexPointer(3, GL_FLOAT, 0, afPos);
  glEnableClientState(GL_TEXTURE_COORD_ARRAY);
  glTexCoordPointer(2, GL_FLOAT, 0, afUV);
  glEnableClientState(GL_COLOR_ARRAY);
  glColorPointer(4, GL_UNSIGNED_BYTE, 0, aubColor);
  glDisableClientState(GL_NORMAL_ARRAY);
  glDrawElements(GL_TRIANGLES, ctIdx, GL_UNSIGNED_INT, auIdx);
  (void)ctVerts;
};

double CostOf(int iWhat, int ct) {
  LARGE_INTEGER li0, li1, liF;
  QueryPerformanceFrequency(&liF);
  GLint i = 0;
  GLfloat af[16];
  QueryPerformanceCounter(&li0);
  for (int k = 0; k < ct; k++) {
    if (iWhat == 0) glGetIntegerv(GL_ACTIVE_TEXTURE_, &i);
    else if (iWhat == 1) glGetFloatv(GL_PROJECTION_MATRIX, af);
    else if (iWhat == 2) { glPushAttrib(GL_ALL_ATTRIB_BITS); glPopAttrib(); }
    else if (iWhat == 3) { glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS); glPopClientAttrib(); }
    else if (iWhat == 4) { Begin(); End(); }
    else glGetError();
  }
  QueryPerformanceCounter(&li1);
  return ct > 0 ? (double)(li1.QuadPart - li0.QuadPart) / liF.QuadPart / ct : 0.0;
};

void ReadProjection(float afProjection[16], float afDepthRange[2]) {
  glGetFloatv(GL_PROJECTION_MATRIX, afProjection);
  glGetFloatv(GL_DEPTH_RANGE, afDepthRange);
};

float ReadDepthAt(int x, int y, float afDepthRange[2]) {
  glGetFloatv(GL_DEPTH_RANGE, afDepthRange);
  float f = -1.0f;
  glReadPixels(x, y, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &f);
  return f;
};

static float _fCutoff = 0.5f;
void SetCutoff(float fCutoff) { _fCutoff = fCutoff; };

static float _afWorldMV[16];
static bool _bWorldMV = false;
void WorldModelview(const float *afModelview) {
  _bWorldMV = afModelview != NULL;
  if (_bWorldMV) memcpy(_afWorldMV, afModelview, sizeof(_afWorldMV));
};

void DrawWorld(const float *afProjection, const float *afDepthRange, unsigned int uTexture, const float *afPos,
  const float *afUV, const unsigned char *aubColor, int ctVerts, const unsigned int *auIdx, int ctIdx, int iBlend) {
  _ctDraws++;
  glMatrixMode(GL_PROJECTION);
  glLoadMatrixf(afProjection);
  glMatrixMode(GL_MODELVIEW);
  if (_bWorldMV) glLoadMatrixf(_afWorldMV);
  else glLoadIdentity();
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glDepthRange(afDepthRange[0], afDepthRange[1]);
  // (added over by its alpha, the depth kept: a glow; blended by it: a trail)
  glDisable(GL_ALPHA_TEST);
  if (iBlend >= 1 && iBlend <= 4) {
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    if (iBlend == 1) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    else if (iBlend == 2) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    else if (iBlend == 3) glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    else glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR);
  } else if (iBlend == 7) {
    // (multiplied double: what's there times twice its colour)
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR);
  } else if (iBlend == 6) {
    // (a stain: what's there times its colour, where its alpha is over the cutoff; pulled towards the view a little)
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GEQUAL, _fCutoff);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f, -2.0f);
  } else if (iBlend == 8) {
    // (blended by its alpha, its depth written, its back faces left out: their triangles wind counter-clockwise seen from
    // their front - as Unity's do in its own axes, kept through ours)
    glDepthMask(GL_TRUE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_CULL_FACE);
    glFrontFace(GL_CCW);
    glCullFace(GL_BACK);
  } else {
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    // (cut where its alpha is under the cutoff)
    if (iBlend == 5) {
      glEnable(GL_ALPHA_TEST);
      glAlphaFunc(GL_GEQUAL, _fCutoff);
    }
  }
  if (uTexture != 0) {
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, uTexture);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    if (iBlend == 7) {
      // (its shader's: twice the texture's colour times the vertices', the alpha the texture's times theirs; then, in
      // the second unit, that colour towards 0.5 - nothing - as that alpha goes)
      static const float afHalf[4] = { 0.5f, 0.5f, 0.5f, 1.0f };
      glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE_);
      glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB_, GL_MODULATE);
      glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB_, GL_TEXTURE);
      glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB_, GL_SRC_COLOR);
      glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_RGB_, GL_PRIMARY_COLOR_);
      glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB_, GL_SRC_COLOR);
      glTexEnvf(GL_TEXTURE_ENV, GL_RGB_SCALE_, 2.0f);
      glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA_, GL_MODULATE);
      glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA_, GL_TEXTURE);
      glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA_, GL_SRC_ALPHA);
      glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_ALPHA_, GL_PRIMARY_COLOR_);
      glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA_, GL_SRC_ALPHA);
      p_glActiveTexture(GL_TEXTURE1_);
      glEnable(GL_TEXTURE_2D);
      glBindTexture(GL_TEXTURE_2D, uTexture);
      glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE_);
      glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB_, GL_INTERPOLATE_);
      glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_RGB_, GL_PREVIOUS_);
      glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB_, GL_SRC_COLOR);
      glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE1_RGB_, GL_CONSTANT_);
      glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB_, GL_SRC_COLOR);
      glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE2_RGB_, GL_PREVIOUS_);
      glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND2_RGB_, GL_SRC_ALPHA);
      glTexEnvf(GL_TEXTURE_ENV, GL_RGB_SCALE_, 1.0f);
      glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA_, GL_REPLACE);
      glTexEnvi(GL_TEXTURE_ENV, GL_SOURCE0_ALPHA_, GL_PREVIOUS_);
      glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA_, GL_SRC_ALPHA);
      glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, afHalf);
      p_glActiveTexture(GL_TEXTURE0_);
    }
  } else {
    glDisable(GL_TEXTURE_2D);
  }
  glEnableClientState(GL_VERTEX_ARRAY);
  glVertexPointer(3, GL_FLOAT, 0, afPos);
  glEnableClientState(GL_TEXTURE_COORD_ARRAY);
  glTexCoordPointer(2, GL_FLOAT, 0, afUV);
  glEnableClientState(GL_COLOR_ARRAY);
  glColorPointer(4, GL_UNSIGNED_BYTE, 0, aubColor);
  glDisableClientState(GL_NORMAL_ARRAY);
  glDrawElements(GL_TRIANGLES, ctIdx, GL_UNSIGNED_INT, auIdx);
  if (iBlend == 6) glDisable(GL_POLYGON_OFFSET_FILL);
  if (iBlend == 8) glDisable(GL_CULL_FACE);
  if (iBlend == 7 && uTexture != 0) {
    glTexEnvf(GL_TEXTURE_ENV, GL_RGB_SCALE_, 1.0f);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    p_glActiveTexture(GL_TEXTURE1_);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glDisable(GL_TEXTURE_2D);
    p_glActiveTexture(GL_TEXTURE0_);
  }
  (void)ctVerts;
};

static unsigned long _ctReads = 0;
unsigned long Reads(void) { return _ctReads; };

bool ReadRGBA(int x, int y, int w, int h, unsigned char *aub) {
  if (wglGetCurrentContext() == NULL) return false;
  _ctReads++;
  while (glGetError() != GL_NO_ERROR) {}
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, aub);
  return glGetError() == GL_NO_ERROR;
};

bool TextureMean(unsigned int uTexture, float afRGB[3]) {
  if (uTexture == 0 || wglGetCurrentContext() == NULL) return false;
  while (glGetError() != GL_NO_ERROR) {}
  if (!glIsTexture(uTexture)) return false;
  GLint iWas = 0;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &iWas);
  glBindTexture(GL_TEXTURE_2D, uTexture);
  int iLevel = -1;
  GLint w = 0, h = 0;
  for (int i = 0; i < 14; i++) {
    GLint wl = 0, hl = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, i, GL_TEXTURE_WIDTH, &wl);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, i, GL_TEXTURE_HEIGHT, &hl);
    if (wl <= 0 || hl <= 0) break;
    iLevel = i;
    w = wl;
    h = hl;
    if (w <= 16 && h <= 16) break;
  }
  static unsigned char aub[64 * 64 * 4];
  bool bOk = false;
  if (iLevel >= 0 && w <= 64 && h <= 64) {
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    glPixelStorei(GL_PACK_SKIP_ROWS, 0);
    glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
    glGetTexImage(GL_TEXTURE_2D, iLevel, GL_RGBA, GL_UNSIGNED_BYTE, aub);
    bOk = glGetError() == GL_NO_ERROR;
    glPopClientAttrib();
  }
  if (bOk) {
    double ad[3] = { 0.0, 0.0, 0.0 };
    for (int i = 0; i < w * h; i++) for (int k = 0; k < 3; k++) ad[k] += aub[i * 4 + k];
    for (int k = 0; k < 3; k++) afRGB[k] = (float)(ad[k] / (255.0 * w * h));
  }
  glBindTexture(GL_TEXTURE_2D, (GLuint)iWas);
  while (glGetError() != GL_NO_ERROR) {}
  return bOk;
};

bool WarmTextureReads(void) {
  static HGLRC hrcDone = NULL;
  const HGLRC hrc = wglGetCurrentContext();
  if (hrc == NULL || hrc == hrcDone) return false;
  hrcDone = hrc;
  GLint iWas = 0;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &iWas);
  GLuint u = 0;
  glGenTextures(1, &u);
  if (u == 0) return false;
  glBindTexture(GL_TEXTURE_2D, u);
  // (as Sam's floors are: opaque, with levels under the finest)
  static unsigned char aub[32 * 32 * 4];
  memset(aub, 128, sizeof(aub));
  glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
  glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
  for (int i = 0, iSide = 32; iSide > 0; i++, iSide /= 2) {
    glTexImage2D(GL_TEXTURE_2D, i, GL_RGB8, iSide, iSide, 0, GL_RGBA, GL_UNSIGNED_BYTE, aub);
  }
  glPopClientAttrib();
  float af[3];
  TextureMean(u, af);
  glBindTexture(GL_TEXTURE_2D, (GLuint)iWas);
  glDeleteTextures(1, &u);
  while (glGetError() != GL_NO_ERROR) {}
  return true;
};

// --- screen reads without the stall: a view's asks into a pixel buffer of its own (GL 2.1), read back once a fence after
// them has passed (GL 3.2's sync; without it: three views on)
#define GL_PIXEL_PACK_BUFFER_   0x88EB
#define GL_STREAM_READ_         0x88E1
#define GL_READ_ONLY_           0x88B8
#define GL_BGRA_                0x80E1
#define GL_SYNC_GPU_COMMANDS_COMPLETE_ 0x9117
#define GL_ALREADY_SIGNALED_    0x911A
#define GL_CONDITION_SATISFIED_ 0x911C
typedef struct __GLsync *GLsync_;
typedef void (APIENTRY *PFN_GenBuffers)(GLsizei, GLuint *);
typedef void (APIENTRY *PFN_BufferData)(GLenum, ptrdiff_t, const void *, GLenum);
typedef void *(APIENTRY *PFN_MapBuffer)(GLenum, GLenum);
typedef GLboolean (APIENTRY *PFN_UnmapBuffer)(GLenum);
typedef GLsync_ (APIENTRY *PFN_FenceSync)(GLenum, GLbitfield);
typedef GLenum (APIENTRY *PFN_ClientWaitSync)(GLsync_, GLbitfield, unsigned __int64);
typedef void (APIENTRY *PFN_DeleteSync)(GLsync_);
static PFN_GenBuffers p_glGenBuffers = NULL;
static PFN_BufferData p_glBufferData = NULL;
static PFN_MapBuffer p_glMapBuffer = NULL;
static PFN_UnmapBuffer p_glUnmapBuffer = NULL;
static PFN_FenceSync p_glFenceSync = NULL;
static PFN_ClientWaitSync p_glClientWaitSync = NULL;
static PFN_DeleteSync p_glDeleteSync = NULL;

static const int ASYNC_PAGES = 6;             // views' asks waiting at most
static const int ASYNC_PER_PAGE = 64;         // a view's asks at most
static const int ASYNC_BYTES = 24 * 24 * 4;   // an ask's pixels at most (the viewmodel's patches)
static const int ASYNC_ANSWERS = 512;         // answers kept, by ticket (more than all the pages hold)
struct AsyncPage {
  GLuint uBuffer;
  GLsync_ sync;
  int ct;             // asks in it
  bool bClosed;       // its fence set: waiting for it
  int ctWaited;       // views it has waited
  unsigned long aulTicket[ASYNC_PER_PAGE];
  int aiBytes[ASYNC_PER_PAGE];
};
struct AsyncAnswer {
  unsigned long ulTicket;
  bool bCome;
  int ctBytes;
  unsigned char aub[ASYNC_BYTES];
};
static AsyncPage _aap[ASYNC_PAGES];
static AsyncAnswer _aaa[ASYNC_ANSWERS];
static int _iPageOpen = -1;
static HGLRC _hrcAsync = NULL;
static bool _bAsyncTried = false, _bAsyncOk = false;
static unsigned long _ulTicketNext = 1, _ctAsyncReads = 0, _ctAsyncForced = 0;

unsigned long AsyncReads(void) { return _ctAsyncReads; };
unsigned long AsyncForced(void) { return _ctAsyncForced; };

bool AsyncReady(void) {
  const HGLRC hrc = wglGetCurrentContext();
  if (hrc == NULL) return false;
  if (hrc != _hrcAsync) {
    // (a new context: the old one's buffers and fences went with it - its asks lost)
    _hrcAsync = hrc;
    _bAsyncTried = _bAsyncOk = false;
    _iPageOpen = -1;
    for (int i = 0; i < ASYNC_PAGES; i++) {
      _aap[i].uBuffer = 0;
      _aap[i].sync = NULL;
      _aap[i].ct = 0;
      _aap[i].bClosed = false;
    }
    for (int i = 0; i < ASYNC_ANSWERS; i++) _aaa[i].ulTicket = 0;
  }
  if (_bAsyncTried) return _bAsyncOk;
  _bAsyncTried = true;
  if (!Ready() || p_glBindBuffer == NULL) return false;
  if (!Load(p_glGenBuffers, "glGenBuffers") || !Load(p_glBufferData, "glBufferData") || !Load(p_glMapBuffer, "glMapBuffer")
    || !Load(p_glUnmapBuffer, "glUnmapBuffer")) return false;
  if (!Load(p_glFenceSync, "glFenceSync") || !Load(p_glClientWaitSync, "glClientWaitSync")
    || !Load(p_glDeleteSync, "glDeleteSync")) p_glFenceSync = NULL;
  for (int i = 0; i < ASYNC_PAGES; i++) {
    GLuint u = 0;
    p_glGenBuffers(1, &u);
    if (u == 0) return false;
    p_glBindBuffer(GL_PIXEL_PACK_BUFFER_, u);
    p_glBufferData(GL_PIXEL_PACK_BUFFER_, ASYNC_PER_PAGE * ASYNC_BYTES, NULL, GL_STREAM_READ_);
    _aap[i].uBuffer = u;
  }
  p_glBindBuffer(GL_PIXEL_PACK_BUFFER_, 0);
  _bAsyncOk = true;
  return true;
};

unsigned long AsyncRead(int x, int y, int w, int h) {
  if (w <= 0 || h <= 0 || w * h * 4 > ASYNC_BYTES || !AsyncReady()) return 0;
  if (_iPageOpen < 0) {
    for (int i = 0; i < ASYNC_PAGES && _iPageOpen < 0; i++) {
      if (_aap[i].bClosed) continue;
      _iPageOpen = i;
      _aap[i].ct = 0;
    }
    // (all of them waiting for the graphics card)
    if (_iPageOpen < 0) return 0;
  }
  AsyncPage &pg = _aap[_iPageOpen];
  if (pg.ct >= ASYNC_PER_PAGE) return 0;
  const unsigned long ulTicket = _ulTicketNext++;
  if (_ulTicketNext == 0) _ulTicketNext = 1;
  AsyncAnswer &an = _aaa[ulTicket % ASYNC_ANSWERS];
  an.ulTicket = ulTicket;
  an.bCome = false;
  an.ctBytes = w * h * 4;
  // (BGRA: the graphics card's own order - copied as it is, no conversion on the way)
  p_glBindBuffer(GL_PIXEL_PACK_BUFFER_, pg.uBuffer);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(x, y, w, h, GL_BGRA_, GL_UNSIGNED_BYTE, (void *)(size_t)(pg.ct * ASYNC_BYTES));
  p_glBindBuffer(GL_PIXEL_PACK_BUFFER_, 0);
  pg.aulTicket[pg.ct] = ulTicket;
  pg.aiBytes[pg.ct] = an.ctBytes;
  pg.ct++;
  _ctAsyncReads++;
  return ulTicket;
};

int AsyncResult(unsigned long ulTicket, unsigned char *aub, int ctBytes) {
  if (ulTicket == 0) return -1;
  const AsyncAnswer &an = _aaa[ulTicket % ASYNC_ANSWERS];
  if (an.ulTicket != ulTicket) return -1;
  if (!an.bCome) return 0;
  memcpy(aub, an.aub, an.ctBytes < ctBytes ? an.ctBytes : ctBytes);
  return 1;
};

// a page's asks read back (RGBA, as ReadRGBA's), the page free again
static void ReadBack(AsyncPage &pg) {
  p_glBindBuffer(GL_PIXEL_PACK_BUFFER_, pg.uBuffer);
  const unsigned char *p = (const unsigned char *)p_glMapBuffer(GL_PIXEL_PACK_BUFFER_, GL_READ_ONLY_);
  if (p != NULL) {
    for (int i = 0; i < pg.ct; i++) {
      AsyncAnswer &an = _aaa[pg.aulTicket[i] % ASYNC_ANSWERS];
      if (an.ulTicket != pg.aulTicket[i]) continue;
      const unsigned char *pFrom = p + i * ASYNC_BYTES;
      for (int b = 0; b < pg.aiBytes[i]; b += 4) {
        an.aub[b] = pFrom[b + 2];
        an.aub[b + 1] = pFrom[b + 1];
        an.aub[b + 2] = pFrom[b];
        an.aub[b + 3] = pFrom[b + 3];
      }
      an.bCome = true;
    }
    p_glUnmapBuffer(GL_PIXEL_PACK_BUFFER_);
  }
  p_glBindBuffer(GL_PIXEL_PACK_BUFFER_, 0);
  if (pg.sync != NULL) p_glDeleteSync(pg.sync);
  pg.sync = NULL;
  pg.ct = 0;
  pg.bClosed = false;
};

void AsyncClose(void) {
  if (_iPageOpen < 0) return;
  AsyncPage &pg = _aap[_iPageOpen];
  _iPageOpen = -1;
  if (pg.ct == 0) return;
  pg.bClosed = true;
  pg.ctWaited = 0;
  pg.sync = p_glFenceSync != NULL ? p_glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE_, 0) : NULL;
};

void AsyncPoll(void) {
  if (!AsyncReady()) return;
  // (asks left open outside a view: closed now)
  AsyncClose();
  for (int i = 0; i < ASYNC_PAGES; i++) {
    AsyncPage &pg = _aap[i];
    if (!pg.bClosed) continue;
    pg.ctWaited++;
    bool bPassed = false;
    if (pg.sync != NULL) {
      const GLenum e = p_glClientWaitSync(pg.sync, 0, 0);
      bPassed = e == GL_ALREADY_SIGNALED_ || e == GL_CONDITION_SATISFIED_;
    } else {
      bPassed = pg.ctWaited >= 3;
    }
    // (a fence not passed for long: read back anyway, waiting for it once)
    if (!bPassed && pg.ctWaited >= 30) {
      bPassed = true;
      _ctAsyncForced++;
    }
    if (bPassed) ReadBack(pg);
  }
};

// (the pixel look's smooth shadows - PixelLook.h)
static GLint _iKeptBinding = 0;
void KeepBinding(bool bKeep) {
  if (bKeep) glGetIntegerv(0x8069 /* GL_TEXTURE_BINDING_2D */, &_iKeptBinding);
  else glBindTexture(GL_TEXTURE_2D, (GLuint)_iKeptBinding);
};

void FilterBound(int iFilter, bool bMipmaps) {
  // (the engine's filtering numbers: magnify, then minify - 1 nearest, 2 linear - then mipmaps between: 1 nearest, 2 linear)
  const int iMag = iFilter >= 100 ? iFilter / 100 : iFilter / 10;
  const int iMin = iFilter >= 100 ? (iFilter / 10) % 10 : iFilter / 10;
  const int iMip = iFilter % 10;
  GLint eMin;
  if (!bMipmaps || iMip == 0) eMin = iMin == 1 ? GL_NEAREST : GL_LINEAR;
  else if (iMin == 1) eMin = iMip == 1 ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_LINEAR;
  else eMin = iMip == 1 ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR;
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, iMag == 1 ? GL_NEAREST : GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, eMin);
};

unsigned int BoundTexture(void) {
  GLint i = 0;
  glGetIntegerv(0x8069 /* GL_TEXTURE_BINDING_2D */, &i);
  return (unsigned int)i;
};

void SmoothBound(bool bMipmaps) {
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, bMipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
};

void SmoothTexture(unsigned int uObject, bool bMipmaps) {
  glBindTexture(GL_TEXTURE_2D, uObject);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, bMipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
};

void Forget(void) {
  // (the context with them is gone: nothing to delete)
  _ctTex = 0;
  _hrcTextures = NULL;
  _ulGeneration++;
};

unsigned long Generation(void) { return _ulGeneration; };

}; // namespace
