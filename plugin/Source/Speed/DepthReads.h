/* UltraSam - Sam's own depth reads without the stall (the owner, 2026-10-22: "the lens flares cost the most FPS - look
 * into optimizing Sam himself"). Sam's lens flares each ask whether their light's hidden: one pixel of the depth buffer
 * read back (glReadPixels, 1x1, GL_DEPTH_COMPONENT) - and a read back makes the CPU wait till the graphics card has drawn
 * all it's been given, every frame (gap_iOptimizeDepthReads 1: once a frame, all together; 2: once in 0.1 s; 0: each
 * one). Here each such read is answered from the last read at that place - or near it, the flare moved a few pixels -
 * done without the stall: into a pixel buffer of the graphics card, fetched once a fence after it has passed (a frame or
 * two), as vmdraw::AsyncRead does for our own lights; and the place is read so again for the frames after. A flare just
 * come (nothing read near it yet) is read as Sam did, once. His flares fade in and out: a frame or two later is unseen.
 *   us_bDepthAsync - on (1) / Sam's own reads (0); us_bDepthCheck - debugging: each answer checked by a read with the
 *   stall too (what it'd have been), the misses counted. */
#ifndef ULTRASAM_DEPTHREADS_H
#define ULTRASAM_DEPTHREADS_H

#include "StdH.h"

namespace depthreads {

extern INDEX us_bDepthAsync;
extern INDEX us_bDepthCheck;

// glReadPixels hooked (opengl32.dll's own - Sam's pointer to it leads here too)
BOOL Init(void);
// A view drawn (OnRenderView - after Sam's world, his flares' reads in it): its asks fenced, the come answers taken.
void OnView(void);
// Counts from now (us_PerfReset).
void Reset(void);
CTString Status(void);

}; // namespace

#endif
