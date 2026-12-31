/* UltraSam - ULTRAKILL's environment gibs: the bits of the floor a hard landing knocks out (its NewMovement.LandingImpact
 * -> SceneHelper.CreateEnviroGibs - D-024, its numbers). A ray 5 u along the way from where it's asked finds the
 * surface; its FootstepSet's gibs for that surface (stone or wood - tools/convert_chunks.py) come out a unit off it,
 * turned any way, each with the hit polygon's own texture (its material swapped for the surface's), thrown 30 u/s away
 * from it, spread 1.5 each way (less from the fourth on); a Rigidbody each (mass 1, falling, no bounce - sliding to a
 * stop), a short grey trail (0.1 s), gone in 5 s (RemoveOnTime). Drawn by the plugin in Sam's world depth, lit by his
 * picture around (D-025). */
#ifndef ULTRASAM_CHUNKS_H
#define ULTRASAM_CHUNKS_H

#include "StdH.h"

namespace chunks {

extern INDEX us_bEnviroGibs;   // 1: its gibs (ULTRAKILL's "environmental hit particles" option)
extern INDEX us_bGibLightEach; // tests: 1 - each bit its own light read (as at first), 0 - one a burst's pile

// CreateEnviroGibs: so many gibs where a ray from vAt along vDir meets the world within 5 u (none - nothing).
void Burst(CEntity *pen, const FLOAT3D &vAt, const FLOAT3D &vDir, INDEX ctGibs);
// A cannonball broken at vAt (its breakEffect's BreakChunks): StoneChunk1..4 twice over, their own texture, each thrown
// up to 45 u/s every way, turned any way; their trail 0.5 s (ChunkBreak1..4 - tools/convert_chunks.py). Not by the
// gibs' option: ULTRAKILL's BreakChunks has none.
void Break(CEntity *pen, const FLOAT3D &vAt);
// A texture of Sam's in GL (its first frame), 0 none.
unsigned int SamTexture(CTextureData *ptd);
// Every tick: their flight.
void OnStep(CEntity *pen);
// After Sam's world: them, in its depth.
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
// A new world: none.
void Reset(void);
void Preload(void);   // its models read ahead - a world's load (Main's US_OnWorldLoad)
CTString Status(void);

}; // namespace

#endif
