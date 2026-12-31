/* UltraSam - ULTRAKILL's Jackhammer (the shotgun's alternative - the owner, 2026-10-21: "that odd jack, the shotgun's
 * alternate"; its ShotgunHammer.cs, numbers read, D-024): the shop's ALTERNATE on a shotgun's variant - Core Eject's
 * Hammer Grenade, Pump Charge's Hammer Pump, Sawed-On's Hammer Saw.
 *   Its swing: fire held - charged in 0.5 s (2 a second), let go charged - its impact (0.5 s before the next). Its tier by
 *   the player's speed (its meter: the speed / 60 u/s, eased 2 a second; over 0.33 yellow, over 0.66 red; down only after
 *   0.5 s under): an enemy in 8 u along the view, or within 2.5 u of 2.5 u ahead - 3, 6, 10 (+4 on his body), a hit stop
 *   of 0.05, 0.25, 0.5 s, the player thrown back (300 x tier + 100 u/s, no less than his speed then); the world or a corpse
 *   instead - a hammer jump (100 x tier + 300 u/s over (jumps + 3) / 3, counted till the ground). A red hit, or a third
 *   yellow in 3 s, overheats it for 7 s (no swing, no speed). Style: BLUNT FORCE 80, HEAVY HITTER 120, FULL IMPACT 240 a
 *   kill; a hit 40 x (tier + 1), BLASTING AWAY 120 red.
 *   Its alternate fire: the Grenade's core thrown (its charge back 0.5 a second); the Pump's pump (up to 3 - its next
 *   impact's explosion: 1 a weak one, 2 twice its size, 3 the super one); the Saw's chainsaw (Saw.h's, as Sawed-On's). */
#ifndef ULTRASAM_HAMMER_H
#define ULTRASAM_HAMMER_H

#include "StdH.h"

namespace hammer {

extern INDEX us_bTestHammerSaw;   // tests: its charged swing let go the moment a saw's in its reach

// A tick with a Jackhammer in hand (iVariant 0 the Grenade, 1 the Pump, 2 the Saw): fire held, the alternate fire held.
void Tick(CEntity *penPlayer, INDEX iVariant, BOOL bFire, BOOL bAlt, const FLOAT3D &vEyes, const FLOAT3D &vDir);
// Every tick (the player's): its charges and overheats come back; not in hand - its swing and its loops off.
void OnStep(CEntity *penPlayer);
void Reset(void);
ULONG Impacts(void);
CTString Status(void);

}; // namespace

#endif
