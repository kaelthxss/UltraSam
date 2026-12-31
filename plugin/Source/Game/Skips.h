/* UltraSam - no level intros, no Netricsa (the owner, 2026-10-20: "destroy the intros and Netricsa" - for everyone, not
 * only the tests): a level's intro (its cinematic camera on the player) skipped as fire would skip it - fire pressed for
 * him every other action while one plays - not the game's ending, its last boss dead (LevelStats.h: its window first, then
 * the ending as Sam made it); Netricsa closed the moment it opens (its own way, turning off). */
#ifndef ULTRASAM_SKIPS_H
#define ULTRASAM_SKIPS_H

#include "StdH.h"

namespace skips {

extern INDEX us_bSkipIntros;   // 1: a level's intro skipped
extern INDEX us_bNoNetricsa;   // 1: Netricsa closed as it opens

// The player's action as it comes: fire while an intro plays.
void OnAction(CEntity *pen, CPlayerAction &pa, BOOL bFresh);
// Every frame: Netricsa closed if it's opening.
void OnFrame(void);
CTString Status(void);

}; // namespace

#endif
