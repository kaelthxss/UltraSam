/* UltraSam - Sam's bodies of water, for ULTRAKILL's electricity in water (D-074, the owner 2026-12-01: "the discharge in
 * water as ULTRAKILL"). ULTRAKILL's Zap runs through "the same water" - one Water volume: every enemy touching it, at any
 * distance, and V1 if he touches it. Sam's water is sectors of zoning brushes whose content one swims in; a pool is often
 * several of them, joined by portals. So on a world's load its water sectors (swimmable and harmless - not lava, not acid:
 * ULTRAKILL's current runs through Water alone) are grouped into bodies: two sectors one body when a portal joins them.
 * An entity touches a body when a point up its box's middle is inside one of its sectors (the engine's TestFields goes by
 * its sectors and its height the same way); a beam enters it where its line first is inside one. */
#ifndef ULTRASAM_WATER_H
#define ULTRASAM_WATER_H

#include "StdH.h"

namespace water {

// A world loaded: its water sectors and bodies found anew.
void OnWorldLoad(CWorld *pwo);
void Reset(void);
// The body of water holding the point (-1: none).
INDEX BodyAt(const FLOAT3D &v);
// The bodies an entity touches (its box bottom to top), up to ctMax of them; how many.
INDEX BodiesOf(CEntity *pen, INDEX *aiBodies, INDEX ctMax);
// Whether it touches that body.
BOOL Touches(CEntity *pen, INDEX iBody);
// A line from vFrom along vDir (a unit vector) fLen long (m): each body it enters, nearest first - its body, how far along
// (0: it starts inside); how many (up to ctMax).
INDEX Along(const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fLen, INDEX *aiBodies, FLOAT *afAt, INDEX ctMax);
CTString Status(void);

}; // namespace

#endif
