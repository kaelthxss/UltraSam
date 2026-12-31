/* UltraSam - ULTRAKILL's knockback on our hits (the owner, 2026-10-22: "да, включённым"), in place of Sam's push by the
 * damage and the mass. Its rules (D-024: read in its code, written here our own way - MECHANICS 3.x):
 *  - a hit's force (its DeliverDamage's: the revolver's beam 5000, a pellet 2500, a nail 3000, a punch 25000, the
 *    Knuckleblaster's 100000, an explosion 50000...) moves the enemy by force / 1000 u/s (its GetHurt: KnockBack(force /
 *    100), there / 10), along the hit; an explosion's up at least half (its y to y + 0.5 at 0.5 or less, to 1 under 1);
 *  - not the big ones (its statues and the poised - D-039) nor the fixed (a turret lodged): they don't move at all;
 *  - its first knockback - or falling in the air - its velocity's height zeroed first; in the air 1 u/s up too;
 *  - its brakes: each of its physics steps (0.008 s) its speed across x 0.95 - on the ground, or in the air unless the
 *    hit was a heavy punch (the Knuckleblaster's) or a cannonball while it was in the air; its charge (force / 150000 a
 *    hit, 0.35 at most) going a second a second; once spent, its brakes themselves fading on the ground (x 0.9995 a
 *    step); it's over spent, slower than 1 u/s, on the ground.
 * Sam's own control of it is left as it is (its NavMeshAgent there is off while it flies): taken, a game saved then
 * would keep it lost. A hit that names no force keeps Sam's push. */
#ifndef ULTRASAM_KNOCKBACK_H
#define ULTRASAM_KNOCKBACK_H

#include "StdH.h"

namespace knockback {

extern INDEX us_bUkKnockback;   // 1: ULTRAKILL's knockback on our hits (0: Sam's push, as before)

enum Flags {
  KF_NOBRAKES = 1,       // no brakes in the air (its useBrakes off: the heavy punch's)
  KF_NOBRAKESAIR = 2,    // none if it's in the air when hit (a cannonball's)
  KF_UPHALF = 4,         // an explosion's: up at least half
};

// The force of our hits while it lives (their DeliverDamage's, ULTRAKILL's units): along each hit's own direction (Sam's
// damage's), or along vDir.
struct Next {
  Next(FLOAT fForce, ULONG ulFlags = 0);
  Next(FLOAT fForce, ULONG ulFlags, const FLOAT3D &vDir);
  ~Next();
  // (the one it stood in for, given back as it ends - one inside another)
  BOOL bWasNamed, bWasDir;
  FLOAT fWasForce;
  ULONG ulWasFlags;
  FLOAT3D vWasDir;
};

// Damage.cpp's hook on an enemy's damage, after Sam's: a hit of the player's that names its force - Sam's push undone
// (its velocity back to vBefore), ours given. Its speed in u/s (0: none - big, fixed, no force; -1: not ours - unnamed,
// off, not movable) - the hit journal's.
FLOAT OnHit(CEntity *penEnemy, const FLOAT3D &vBefore, const FLOAT3D &vDirection);
// A push with no hit (its DeliverDamage of 0 - the engine's damage of nothing reaches no one): the Knuckleblaster's band
// off a cannonball.
void Push(CEntity *penEnemy, FLOAT fForce, ULONG ulFlags, const FLOAT3D &vDir);
// Every tick: the knocked back braked, their charge spent.
void OnStep(void);
// One's knockback over at once (caught by the Whiplash: its pull is its velocity now) - Sam's control given back.
void Forget(ULONG ulID);
// Sam's damage of a wall or a floor met fast (his collision's DMT_IMPACT) on one flying from our knockback: none - its
// knockback hurts nothing it meets (its canWallsplat is never read). TRUE: spared (counted, logged).
BOOL SpareImpact(CEntity *penEnemy, FLOAT fDamage);
void Reset(void);
CTString Status(void);

}; // namespace

#endif
