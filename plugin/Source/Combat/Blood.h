/* UltraSam - ULTRAKILL's healing by blood (M4.2, its Bloodsplatter and Machine.GetHurt - D-026): a hit on an enemy
 * splashes blood that heals the player standing in it for a moment.
 *
 * Each hit by the player (any weapon: Sam's CEnemyBase::ReceiveDamage is patched, Damage.cpp) leaves a splash at the hit
 * - its trigger sphere heals the player once if he's in it within 0.25 s. By the hit (ULTRAKILL's damage, Sam's divided
 * by K_DMG): through the crit point - the head's (30 hp, 7 u); 1 or more, or killing - a limb's low on its box (20, 6 u),
 * else the body's (10, 5 u); less - a small one (10, 5 u); an explosion: only killing, 3 hp. Healing goes up to 100 less
 * the hard damage (Damage.h). Healed: the screen flashes green a moment (its hpFlash).
 *
 * Seen: ULTRAKILL's own blood (Particles.h: its gore by the splash's kind, a kill's splatter); Sam's own on enemies off
 * while ours is on (D-029: his session's sp_iBlood 0, as it was after). */
#ifndef ULTRASAM_BLOOD_H
#define ULTRASAM_BLOOD_H

#include "StdH.h"

namespace blood {

extern INDEX us_bBlood;   // 1: blood heals

// Damage.cpp's CEnemyBase::ReceiveDamage: the player hurt an enemy (fDamage Sam's; iZone where - Damage.h's HitZone).
void OnEnemyHurt(CEntity *penEnemy, enum DamageType dmt, FLOAT fDamage, const FLOAT3D &vHit, INDEX iZone, BOOL bKilled);
// While one lives, the hits' gore is the head's wherever they land (ULTRAKILL's Enemy.HandleBloodSelection: the hitter
// "heavypunch" - the Knuckleblaster's punch - or "hammer" - the Jackhammer's hit - heals as a headshot, 30 HP).
struct HeadGore { HeadGore(void); ~HeadGore(void); };
// While one lives, the hits are the electricity's (the zapper, a zap, the aftershock, a conducting water - dealt to Sam
// as explosions): their gore as an ordinary hit's (ULTRAKILL's hitters "zapper", "zap", "aftershock").
struct Electric { Electric(void); ~Electric(void); };
BOOL ElectricNow(void);   // (one lives now)
// An aftershock on a nailed enemy (EnemyIdentifier.PreShockBleed): a nail of his a healing splash, 10 HP (if he lives).
void NailBleed(CEntity *penEnemy, const FLOAT3D &vAt);
// Every tick (the player's): the splashes still wet, the player in them healed.
void OnStep(CEntity *penPlayer);
// After the gun is drawn: the green flash of a heal.
void OnRenderView(CDrawPort *pdp);
void Reset(void);
// Plugin end: Sam's blood as it was.
void Shutdown(void);
// The game's settings' file being written (SavedSettings.h, InitStore): Classics Patch's blood theme and colour the player's for it,
// then ours again.
void ForFile(BOOL bHis);
CTString Status(void);

}; // namespace

#endif
