/* UltraSam - the damage on the screen (the owner, 2026-10-21: "I need the damage debugged on the screen, somewhere easy
 * to see but not in the middle - to aim"): each of the player's hits on an enemy - its dry damage in ULTRAKILL's numbers
 * (ours / us_fDamageScale), to set against ULTRAKILL's; and a combo's sum - the hits on one enemy each within 1.5 s of
 * the last. Drawn by the HUD at the top left (Hud.cpp); on and off in our options (us_bDamageDebug). */
#ifndef ULTRASAM_DAMAGEDEBUG_H
#define ULTRASAM_DAMAGEDEBUG_H

#include "StdH.h"

namespace dmgdebug {

extern INDEX us_bDamageDebug;   // 1: the damage on the screen

// A hit by the player on an enemy (Damage.cpp's hook): fDamage as given, his health before and after.
void OnHit(CEntity *penEnemy, FLOAT fDamage, FLOAT fBefore, FLOAT fAfter, BOOL bKilled);
// What the HUD draws now: its lines, newest first, and their alphas (fading out after 4 s).
struct Line { CTString str; FLOAT fAlpha; COLOR col; };
INDEX Lines(Line *alines, INDEX ctMax);
void Reset(void);

}; // namespace

#endif
