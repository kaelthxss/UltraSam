/* UltraSam - ULTRAKILL's explosions (its Explosion, by its code - D-024). Each of its prefabs has two spheres growing from
 * its start - its scale up by 0.05 x speed a FixedUpdate: its damage sphere (each enemy it touches hurt once - its damage
 * / 10 - the player too, his own dash keeping its hurt off - not its launch, the owner's dash boost; past half its maxSize
 * its damage / 1.5; past its maxSize gone) and
 * its push sphere (faster and bigger; damage 0, the enemies' only - its prefabs' canHit EnemiesOnly: pushed, unhurt; not
 * the player - D-067). The player touched by a sphere that reaches him (the damage sphere; a harmless one's push) is
 * launched (NewMovement.LaunchFromPoint: 200 x as deep as he's inside its maxSize - all of it while "jumping", 0.5 s after
 * a jump or a launch - from its centre, up at least half of it; his velocity zeroed, an impulse of 8 x that over his mass
 * 100), unless an explosion's damage got him in the last 0.5 s (0.8 for 50 or more: his hurt invincibility - its
 * "exploded"), or a push already did in the last 0.5 s (its safeExplosionLaunchCooldown; a hurting sphere ignores that):
 *   BIG    - Explosion Big (the cannonball's when shot - MECHANICS 3.1b): 2.69 u to 13.5 u, 5 an enemy, 50 the player;
 *            its push to 18 u;
 *   NORMAL - Explosion (a core's, a rocket's, a boosted pellet's): 2.68 u to 6 u, 3.5 an enemy, 35 the player; push to 8;
 *   SUPER  - Explosion Super (a core of the shotgun's shot by the revolver, a levelled rocket's): speed 1.75, to 12 u,
 *            7 an enemy (its enemyDamageMultiplier 2), 35 the player; push to 16;
 *   PUMP   - Pump Charge's overpump (Explosion, all its spheres' damage 50, its maxSize x1.5): to 9, push to 12 - both 50.
 * Flags: F_ROCKETJUMP - a rocket's into the world (Explosion Rocket Harmless: its push a rocket jump - 100 / ((jumps +
 * 3) / 3), its jumps counted till he's on the ground; its wind 0.75 s); F_BOOSTED - a boosted pellet's (Projectile.boosted:
 * launched at its speed - max(60 u/s, his own) - from its centre, up at least half of it). */
#ifndef ULTRASAM_BLAST_H
#define ULTRASAM_BLAST_H

#include "StdH.h"

namespace blast {

struct Kind {
  FLOAT fFrom, fGrow, fMax;   // u: its radius at the start; its damage sphere's growth (x its start a second); its maxSize
  FLOAT fDamage, fPlayer;     // ULTRAKILL's to an enemy (its damage / 10); the player's (its damage)
  const char *strEffect;      // its look (Mods/UltraSam/Particles)
  const char *strLog;         // its log lines' name
  BOOL bSuperSound;           // its sound: Explosion 2 (the super one's), else Explosion 1
  FLOAT fPitch, fHear;        // its sound's pitch; u: heard to (fading on the way - its source's max distance)
  FLOAT fPushGrow, fPushMax;  // its push sphere: its growth (as fGrow), its maxSize
  FLOAT fPushPlayer;          // ...whom it touches: PUSH_ENEMIES_UNHURT - the enemies' only, damage 0 (the prefabs');
                              // PUSH_ENEMIES - the enemies' only, hurt (the overpump's); 0 - the player's (none now)
  BOOL bHalved;               // its prefab's "halved" set: its damage never / 1.5 past half its size
  BOOL bHarmless;             // HARMLESS's: no damage sphere; its push sphere on all - see there; its own sound
  FLOAT fKnock;               // its push on the enemies x this (0: x1, ULTRAKILL's) - a parried shot's half (StartParried)
  BOOL bParried;              // a parried shot's (StartParried): fist::ParryUnmoved's enemies not pushed at all
};
static const FLOAT PUSH_ENEMIES = -1.0f;
// (its push sphere the enemies' only and its damage 0: they're pushed, unhurt - every prefab's Sphere_8 (1), canHit
// EnemiesOnly: Explosion, Explosion Super, Explosion Big)
static const FLOAT PUSH_ENEMIES_UNHURT = -2.0f;
extern const Kind BIG;
extern const Kind NORMAL;
extern const Kind SUPER;
extern const Kind PUMP;
// MALICE - the Malicious railcannon's (Explosion Malicious Railcannon): speed 1.5, to 13.5 u, 6.25 an enemy (its 50 x
//          1.25), 50 the player - all the way (its prefab halved already); its second sphere harmless, enemies' only
extern const Kind MALICE;
// KNUCKLE - the Knuckleblaster's blast wave (Explosion Wave Knuckleblaster): speed 2.5, to 12 u, 1 an enemy (its damage
//           10), halved already; the enemies' only (F_NOPLAYER) - its push along the view (ForceLast)
extern const Kind KNUCKLE;
// HARMLESS - a rocket's into anything not an enemy (Grenade.Collision: harmless; its harmlessExplosion, Explosion Rocket
//            Harmless): its damage sphere off - not in its ExplosionController's toActivate, so never on: none hurt, he
//            nor they; its push sphere alone (speed 2.5, to 8 u, damage 0, on all, its rocketExplosion - a rocket jump's
//            push: F_ROCKETJUMP): he's launched, the enemies pushed (50000, up at least half) unhurt, Sam's walls broken as
//            our rocket's blast did (ULTRAKILL's Breakable.Break of its 0 breaks all with no durability); its look without
//            the fireball and its light (ExplosionHarmless), its own sound (Explosion Harmless, pitch 1 +-0.25, to 75 u).
//            Gasoline where it went off: the usual one (Grenade.Explode's TryIgniteAt first - Rockets.cpp). The owner,
//            2026-11-20: "a rocket shot under yourself doesn't hurt in ULTRAKILL"; ours hurt him 35
extern const Kind HARMLESS;
// HAMMERWEAK - the Jackhammer's pumped hit, a pump or two (Explosion Hammer Weak): speed 2.5, to 4 u (8 with two pumps),
//              3.5 an enemy, halved already; the enemies' only (start it with F_NOPLAYER), no gasoline lit, no push sphere
extern const Kind HAMMERWEAK;
// PARRIED (StartParried) - an enemy's shot he parried, where it ends - on an enemy or a wall (Punch's
//          parriedProjectileHitObject: Explosion - its damage sphere 35, to 6 u, speed 1, on all; its push sphere to 8 u,
//          speed 2.5, the enemies' only): its damage the shot's if more (Projectile.CreateExplosionEffect), an explosive
//          shot's its own (Projectile.Explode)
void StartParried(const FLOAT3D &vAt, FLOAT fUkDamage);
// F_NOPLAYER - the player not touched (canHit EnemiesOnly: the Malicious railcannon's off one of his rockets)
// F_ULTRABOOST - a core or rocket the Malicious railcannon set off (Grenade.Explode's ultrabooster): within 12 u he's
// launched once more with all of its push (its second LaunchFromPoint, as while jumping - the two impulses add up), and
// hurt 35 within 3 u, else 50.
// Its spheres also send the enemies' shots in them off, away from its centre at 65 u/s or faster, the player's now.
// F_FUP - a rocket the Whiplash brought back blown up at him (Grenade.Explode's fup: Explosion.isFup) - launched at
// 60 u/s from its centre, up at least half of it: moving - on along his way, standing - straight up
enum { F_NONE = 0, F_ROCKETJUMP = 1, F_BOOSTED = 2, F_NOPLAYER = 4, F_ULTRABOOST = 8, F_FUP = 16 };

// One at vAt (m): its look spawned, its spheres grow over the next ticks.
// fSize: maxSize and growth x; fExtra: ULTRAKILL's damage to an enemy added (a beam's addedDamage - its explosion's damage
// + round(added x 20): / 10 x its enemyDamageMultiplier here; the player's stays - its playerDamageOverride)
void Start(const FLOAT3D &vAt, const Kind &k, FLOAT fSize = 1.0f, INDEX iFlags = F_NONE, FLOAT fExtra = 0.0f);
// No explosion launches him for this long - hurt still (NewMovement.explosionLaunchResistance: a hammer jump's 0.5 s).
void LaunchResistance(FLOAT fSeconds);
// A parry: "exploded" off - the next explosion may launch him at once (NewMovement.Parry).
void ClearExploded(void);
// "Exploded" now: hurt by an explosion lately (its hurt invincibility's 0.5 / 0.8 s) - no launch, and an explosion's blood
// doesn't heal him (NewMovement.GetHealth: fromExplosion while exploded).
BOOL Exploded(void);
// The one just started pushes one way (its playerProjectileForceDirection): the shots it sends off go along vDir.
void ForceLast(const FLOAT3D &vDir);
// The one just started meets the player, the tick it's made, as he was fBack s before this tick's place (his velocity's
// way back): where ULTRAKILL's physics met him with it - a rocket's, a step after it blew up within the tick (Rockets.cpp).
void BackLast(FLOAT fBack);
// The player where ULTRAKILL's explosions measure V1 from (Explosion.Collide, LaunchFromPoint: its transform) - 1.5 u over
// his feet, 0.375 u sliding or ducked (m).
FLOAT3D Middle(CEntity *penPlayer);
// Every tick: the spheres grow, those they touch hurt, the player launched.
void OnStep(CEntity *penPlayer);
// A new world: none.
void Reset(void);
ULONG Count(void);   // growing now
ULONG Launched(void);   // the player launched by them so far
CTString Status(void);
extern INDEX us_bBlastLaunch;   // 1: ULTRAKILL's launch of the player by an explosion (its rocket jumps)

}; // namespace

#endif
