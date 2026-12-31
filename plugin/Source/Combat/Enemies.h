/* UltraSam - Sam's enemies as ULTRAKILL weighs its own (D-039): light ones (its HookArm.lightEnemies - Filth, Stray,
 * Schism, Soldier, Drone, Streetcleaner: the Whiplash pulls them to the player), big ones (its "spider" for the style -
 * statues, the Malicious Face, the big machines: BIG KILL, no knockback), the rest heavy. Sam's have no such marks: a
 * table by class (the owner's choice, 2026-10-22), by kind where a class has small and big ones; a class not in it (a
 * mod's) - by its box, as the night of 2026-10-22 had it. */
#ifndef ULTRASAM_ENEMIES_H
#define ULTRASAM_ENEMIES_H

#include "StdH.h"

namespace enemies {

enum Weight { W_LIGHT = 0, W_HEAVY = 1, W_BIG = 2 };

// Its weight (an enemy of Sam's).
Weight WeightOf(CEntity *penEnemy);
// It never moves from its place (a cannon on its stand): no knockback.
BOOL Fixed(CEntity *penEnemy);
// Its weight's name ("light", "heavy", "big").
const char *WeightName(Weight w);
// Tests: each live enemy's class, kind and weight (a line each).
void TestWeights(void);
// In Sam's water: any of it (ULTRAKILL's Water trigger touched - its fire put out, wet) / two thirds of its height and
// more (Water.TryGetSurfaceAndIsSubmerged: the surface over the point a third down from its collider's top -
// EnemyIdentifier.underwater, its gore the underwater kind).
BOOL TouchingWater(CEntity *penEnemy);
BOOL Submerged(CEntity *penEnemy);

}; // namespace

#endif
