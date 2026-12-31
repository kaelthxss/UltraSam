/* UltraSam - Sam's walls that break, under our guns. A Moving Brush with health and a DestroyableArchitecture take
 * explosions, projectiles and cannonballs only (their ReceiveDamage): our guns deal bullets and close range, our blasts
 * hurt the enemies alone - the walls stood. ULTRAKILL's breakables (Breakable) break under its explosions, its cannonball,
 * the Knuckleblaster, the railcannon and the hammer: the same hits here, in Sam's numbers for Sam's walls -
 *   an explosion or a hit by its damage: Sam's rocket on a wall (its direct 100 + its range 50 - Projectile.es) for our
 *   rocket's blast (3.5 an enemy), the others as much more as they hurt an enemy more;
 *   a hit that breaks one at once there (Cannonball, a heavy Punch - their Break()): Sam's cannonball at its full speed
 *   (CannonBall.es IRON_DAMAGE_MAX 750).
 * What a wall does with it is Sam's: its health (the scripted ones' 10000 hold as they did), its debris, its events.
 * And the Exotech Larva's wall batteries (Tower of Babylon: 4, 750 each - its charger heals it 400 a second while one
 * stands): no enemy, a model - our rockets went through them, our blasts passed them by; now they break as the walls do
 * (Sam's rocket on one 150: 5 a battery, as his own).
 * And Sam's statues (a ModelHolder2 with a ModelDestruction): models too - our rockets went through them, our blasts
 * passed them by (the tester, 2026-11-04: "statues don't break from an explosion"). Now our rockets go off on them and
 * our blasts, cannonballs, railcannon and heavy punches reach them as the batteries; how one takes it is Sam's
 * (ModelHolder2.es: an explosion x1.5, a cannonball whole; a bullet nothing on rock). */
#ifndef ULTRASAM_BREAKABLES_H
#define ULTRASAM_BREAKABLES_H

#include "StdH.h"
#include <vector>

namespace breakables {

static const FLOAT OUTRIGHT = -1.0f;   // Hit's fUk: a hit that breaks one at once in ULTRAKILL

extern INDEX us_bBreakWalls;   // 0: as before - our guns don't touch Sam's walls

// A Moving Brush or a DestroyableArchitecture (what Sam's range damage of a rocket reaches - its own ReceiveDamage
// tells the walls that break from the doors), or a battery, or a statue.
BOOL Is(CEntity *pen);
// The Exotech Larva's wall battery, standing (its health over 0 - a broken one stays, its Destroyed waiting forever).
BOOL IsBattery(CEntity *pen);
// Sam's statue: a ModelHolder2 with a ModelDestruction (a broken one's gone, or its next phase - a statue of its own).
BOOL IsStatue(CEntity *pen);
// A model that breaks: a battery or a statue (what our rays that find walls don't see).
BOOL IsModel(CEntity *pen);
// An explosion's sphere (fR m about vAt, its damage to an enemy fUk) on the walls it touches, each once (aulHit).
void Blast(CEntity *penPlayer, const FLOAT3D &vAt, FLOAT fR, FLOAT fUk, std::vector<ULONG> &aulHit, const char *strWhat);
// A hit on penHit (any - not a wall: nothing): fUk its damage to an enemy, or OUTRIGHT. TRUE: the wall broke.
BOOL Hit(CEntity *penPlayer, CEntity *penHit, const FLOAT3D &vHit, const FLOAT3D &vDir, FLOAT fUk, const char *strWhat);
// The batteries and statues a line passes (from vFrom along vDir, fLen m, fR m thick) - our rays that find walls see
// brushes only, they're models: each hit as Hit has it (bAll: every one - a beam that pierces; else the nearest), none for
// fUk 0.
// The nearest (NULL: none) - how far along in *pfAt.
CEntity *BatteriesAlong(CEntity *penPlayer, const FLOAT3D &vFrom, const FLOAT3D &vDir, FLOAT fLen, FLOAT fR, FLOAT fUk,
  BOOL bAll, const char *strWhat, FLOAT *pfAt = NULL);
// Tests: a blast (its kind's damage) or a hit on the nearest breakable wall within fMax m - "blast|hit|outright fMax".
void Test(CEntity *penPlayer, const char *strArgs);
void Reset(void);
CTString Status(void);

}; // namespace

#endif
