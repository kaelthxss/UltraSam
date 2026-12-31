/* UltraSam - damage to Sam's player by V1's rules. M1: none while dashing (wiki: "briefly immune to almost all forms
 * of damage") - falling into an abyss still kills. Sam's CPlayer::ReceiveDamage is patched (as SeriousHL's Hev.cpp
 * does for its armour).
 *
 * M4.2, hard damage (ULTRAKILL's NewMovement antiHp - D-026): 35% of each hit taken (health 100 or less) can't be healed
 * for a while - healing goes up to 100 less it (at most 99). It starts going after a cooldown - 1 s (2 from Violent on)
 * and 1 more for each 20 of the hit, going 1 a second - then goes 15 a second (a style rank from 4 on: faster - Style.h
 * later). From ULTRAKILL's Standard on (Sam's Normal); Sam's Tourist and Easy are its Harmless and Lenient: none.
 * Healing of any kind - blood, a parry, Sam's own items - stops at that line.
 *
 * And Sam's CEnemyBase::ReceiveDamage is patched: a hit by the player on an enemy - its blood (Blood.h). */
#ifndef ULTRASAM_DAMAGE_H
#define ULTRASAM_DAMAGE_H

#include "StdH.h"

namespace damage {

extern INDEX us_bHardDamage;   // 1: ULTRAKILL's hard damage
extern INDEX us_iDifficulty;   // ULTRAKILL's difficulty (0 Harmless .. 4 Brutal); -1: from Sam's (gam_iStartDifficulty + 1)
extern INDEX us_iTestDummy;   // an enemy's id: hit as any (our blood, knockback, style), none of Sam's damage - it never dies or wakes

// Plugin startup: patch Sam's player. FALSE: damage stays Sam's.
BOOL Init(void);
// Every tick (the player's): the hard damage's cooldown and going; healing above its line taken back.
void OnStep(CEntity *penPlayer);
// Every tick: Sam's Exotech Larva's own ReceiveDamage patched as his CEnemyBase's is - once a world with one comes (its
// address only in its vtable; Damage.cpp).
void HookLarva(void);
// The player healed by fHealth (at least 1 - ULTRAKILL's GetHealth): up to 100 less the hard damage. Returns how much.
FLOAT Heal(CEntity *penPlayer, FLOAT fHealth);
// The hard damage now (0..99) and its cooldown (s).
FLOAT HardDamage(void);
FLOAT HardCooldown(void);
// The hard damage taken to fAmount more (the Whiplash's pull: 66 a second, to 50 - NewMovement.ForceAddAntiHP, its health
// not lowered: no more than 100 less it; its cooldown 1 (2 from Violent) and a 20th of what it grew).
void AddHardDamage(CEntity *penPlayer, FLOAT fAmount, FLOAT fCap);
// ...a hit's hard part made bigger (its hardDamageMultiplier over 0.35): more of it, its cooldown the hit's own
void AddHardOnly(CEntity *penPlayer, FLOAT fAmount);
// ULTRAKILL's difficulty in play (0..4)
INDEX Difficulty(void);
// Where a hit on an enemy went, as ULTRAKILL's tags have it: its head - the hit's line through its crit point (as our guns
// tell a headshot); a limb - low on its box (Sam's enemies have none: their legs); else its body.
enum HitZone { HZ_BODY = 0, HZ_HEAD = 1, HZ_LIMB = 2 };
HitZone Zone(CEntity *penEnemy, const FLOAT3D &vHit, const FLOAT3D &vDirection);
void Reset(void);
CTString Status(void);
// The player's bombs (ours): a Kamikaze or a Bomberman the player kills blows up - the enemies its blast kills are his
// (CHAIN REACTION). Deliver: one punched back killed by him so (SPECIAL DELIVERY - Fist.h). Their kills so far.
void Deliver(CEntity *penPlayer, CEntity *penBomb, FLOAT fDamage);
// A bomb punched back: his for 3 s - its blast's kills his, the blast sparing him.
void MarkDelivered(CEntity *penBomb);
ULONG BombKills(void);
// Tests: "<amount>" - a bullet's damage from the world's first brush to the player; prints health before and after.
void TestDamage(CEntity *penPlayer, const char *strArgs);

}; // namespace

#endif
