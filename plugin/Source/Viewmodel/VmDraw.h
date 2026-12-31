/* UltraSam - the viewmodel's raw OpenGL (D-006 variant B). Compiled without the engine headers (the engine has its own
 * GL typedefs), so only plain types cross here. Every GL state touched is saved and restored, so Sam's own GL state
 * cache stays valid - the pattern of SeriousBridge's GlDraw (D-009/D-023: its frame, rewritten here). */
#ifndef ULTRASAM_VMDRAW_H
#define ULTRASAM_VMDRAW_H

namespace vmdraw {

// The GL entry points past 1.1 found in the current context. FALSE: no GL (or too old) - nothing is drawn.
bool Ready(void);
// A pass: Sam's GL state saved; the fixed pipeline, texture unit 0 alone, no fog, blend, lighting, alpha test.
void Begin(void);
void End(void);
// (self-check) Passes begun inside a pass or ended outside one - 0 always (an End forgotten broke Sam's 2D drawing).
unsigned int Unpaired(void);
// Inside a pass: the current viewport (x, y, w, h).
void GetViewport(int aiViewport[4]);
// Inside a pass: the depth buffer cleared in the current viewport (the gun over the world, never into a wall).
void ClearDepth(void);
// The gun's draws in the first sliver of the depth buffer (on) - over the world as a cleared depth would put it, but the
// world's depth kept: Sam reads it late in the frame for his lens flares (cleared, they all showed through the walls).
void GunDepth(bool bOn);
// Inside a pass: an RGBA8 texture (rows top-down), point-filtered if bSharp (ULTRAKILL's are); 0 if it failed.
unsigned int MakeTexture(int w, int h, const void *pRGBA, bool bSharp);
// Inside a pass: triangles in the camera's space (looking down -z) through this projection (4x4, column-major as GL
// takes it), the texture modulated by the vertex colours, depth tested; iMode 0: opaque, depth written; 1: added over
// what's there (glow), depth not written; 2: added, no depth test (on the screen); 3: added by its alpha, no depth
// test (a sprite on the screen); 4: blended by its alpha, no depth test (a picture or a panel on the screen); 6: added
// by its alpha, depth tested (a glow inside the gun's own parts); 7: blended by its alpha, depth tested (a sprite on the
// gun, behind its parts nearer the eye - Unity's Sprites-Default).
void Draw(const float *afProjection, unsigned int uTexture, const float *afPos, const float *afUV,
  const unsigned char *aubColor, int ctVerts, const unsigned int *auIdx, int ctIdx, int iMode);
// The current GL projection (4x4 column-major) and depth range - as Sam left them (his model rendering's view).
void ReadProjection(float afProjection[16], float afDepthRange[2]);
// (a GL call's cost, measured: ct times in a row, the seconds one took - us_iGLCost: 0 glGetIntegerv, 1 glGetFloatv of
// the projection, 2 glPushAttrib(all) + glPopAttrib, 3 glPushClientAttrib(all) + its pop, 4 Begin + End, 5 glGetError)
double CostOf(int iWhat, int ct);
// (tests) The depth buffer's value at a pixel (GL's: from the bottom), the depth range set now.
float ReadDepthAt(int x, int y, float afDepthRange[2]);
// Inside a pass: triangles in the view's space through Sam's own projection and depth range (ReadProjection) - into
// his world's depth. iBlend 0: opaque, depth tested and written; 1: added by its alpha (a glow); 2: blended by its alpha
// (a trail); 3: premultiplied (one, one less its alpha); 4: multiplied double (the colour there times twice its own) - the
// blends depth tested, not written; 5: alpha tested (SetCutoff), depth written; 6: a stain - what's there times its
// colour where its alpha passes the cutoff, a polygon offset towards the view; 7: multiplied double (Unity's
// Particles/Multiply (Double)) - what's there times twice the texture's colour pulled to 0.5 by the vertices' alpha (the
// texture's own alpha baked into its colour beforehand); 8: blended by its alpha, its depth written, its back faces left
// out (ULTRAKILL's psx/vertexlit/transparent/zwrite: the slam's ring). uTexture 0: none (the colours alone).
void DrawWorld(const float *afProjection, const float *afDepthRange, unsigned int uTexture, const float *afPos,
  const float *afUV, const unsigned char *aubColor, int ctVerts, const unsigned int *auIdx, int ctIdx, int iBlend = 0);
// The alpha test's cutoff for DrawWorld's 5 (0..1).
void SetCutoff(float fCutoff);
// The graphics card as GL names it: 0 its vendor, 1 its renderer, 2 GL's version ("" - no GL yet).
const char *GLName(int iWhich);
// Its video memory (MB) by AMD's or NVIDIA's own query: free (bTotal false) or all (NVIDIA's only); -1 - none of them.
int VideoMemoryMB(bool bTotal);
const char *VideoMemoryQuery(void);
// The next DrawWorlds' points through this first (GL's column-major 4x4: from the space they were built in to the
// view's - the effects built on the helper thread by the frame before's view, Particles.h); NULL: as they are (the
// view's own space).
void WorldModelview(const float *afModelview);
// The frame's pixels (RGBA8) in a rectangle from its bottom left (GL's). false: none read.
// The screen reads so far (each stalls the graphics card: Perf.h counts them a frame).
unsigned long Reads(void);
// Our draws so far (Draw's and DrawWorld's: each one GL draw - Perf counts them a frame)
unsigned long Draws(void);
bool ReadRGBA(int x, int y, int w, int h, unsigned char *aub);
// A texture's colour on the whole (r g b, 0..1): its first level of 16 texels a side or fewer read back, what was bound put
// back (0.2 to 0.6 ms: once a texture). false: no such texture, or no level small enough.
bool TextureMean(unsigned int uTexture, float afRGB[3]);
// The first such read of a run costs the driver its own start (299 ms on the owner's card, 2026-12-03): taken here, of a
// texture of its own, as a level loads. true: taken now (once a context).
bool WarmTextureReads(void);
// The same without the stall: the graphics card copies the pixels into a buffer of its own when it gets there, and they
// are read back once a fence set after them has passed - a frame or two later. Asked: its ticket (0 - none: no such
// buffers in this GL, or all of them waiting). Its answer: 1 - come (w*h pixels RGBA8 copied, rows from the bottom);
// 0 - not yet; -1 - lost (a new context, or its place taken by a later ask). Each view: AsyncPoll at its start (the
// answers whose fences have passed read back), AsyncClose at its end (its asks' fence set).
bool AsyncReady(void);
unsigned long AsyncRead(int x, int y, int w, int h);
int AsyncResult(unsigned long ulTicket, unsigned char *aub, int ctBytes);
void AsyncPoll(void);
void AsyncClose(void);
// (Perf) asked so far; read back with a stall (a fence not passed for long)
unsigned long AsyncReads(void);
unsigned long AsyncForced(void);
// Our textures were made in the context current now (else Sam recreated it: make them again).
bool SameContext(void);
// Our textures forgotten (Sam recreated its context: they're gone with it).
void Forget(void);
// An engine texture made smooth (linear; trilinear down with mipmaps) - the binding as it was kept around a run of them.
void KeepBinding(bool bKeep);
void SmoothTexture(unsigned int uObject, bool bMipmaps);
// The texture bound now made smooth.
void SmoothBound(bool bMipmaps);
// The texture bound now (its name).
unsigned int BoundTexture(void);
// The texture bound now given the engine's filtering by its number (11 nearest with mipmaps...).
void FilterBound(int iFilter, bool bMipmaps);
// How many times they were (a model's textures made in an older one are made again).
unsigned long Generation(void);

}; // namespace

#endif
