/* UltraSam - the Screwdriver railcannon's drill (its prefab Harpoon Malicious: Harpoon with drill on, by its own code -
 * D-024, its numbers): shot from the view at 250 u/s, falling by ULTRAKILL's gravity (its Rigidbody's); its tip 3 u
 * ahead of its back (its trigger box). Into a live enemy: 3 to him (x us_fDamageScale) - and stuck in him, drilling: a
 * hit a tick (its drillCooldown 0.05 s), 0.0625 each, 116 of them (5.8 s), its drill sound rising from pitch 1 to 1.5;
 * then broken (BreakParticleMetalSaw). Killed by that first hit: on through him with what's left of its 3. His death while
 * it drills: broken a second on. Into the world: broken at once (no breakables in Sam's). Not in anyone 5 s after it
 * was shot (or punched): broken. Punched (the Feedbacker on the enemy it drills - its last one): from the view along it at
 * 150 u/s, no gravity, 4 + 0.0625 a hit it had left to him (its drillpunch), its 3 again, its hits again - on through him
 * into the next. Style: a drill hit 4 (its "drillhit"), a kill by it SCREWED (120); the punch CORKSCREW BLOW (60), a kill
 * by it GIGA DRILL BREAK (120); its first hit's kill 45 (its "harpoon"). Not here: a corpse impaled and carried; its
 * TimeBomb (8 s - it's broken sooner); its trail. */
#ifndef ULTRASAM_DRILL_H
#define ULTRASAM_DRILL_H

#include "StdH.h"

namespace drill {

// A drill shot from vEyes along vDir (the view's).
void Fire(CEntity *penPlayer, const FLOAT3D &vEyes, const FLOAT3D &vDir);
// The Feedbacker's hit on penEnemy: the last drill drilling him punched on along vAhead (TRUE: one was).
BOOL Punch(CEntity *penPlayer, CEntity *penEnemy, const FLOAT3D &vEyes, const FLOAT3D &vAhead);
// Every tick: their flight, their drilling.
void OnStep(CEntity *penPlayer);
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
void Reset(void);
void Preload(void);   // its models read ahead - a world's load (Main's US_OnWorldLoad)
CTString Status(void);

}; // namespace

#endif
