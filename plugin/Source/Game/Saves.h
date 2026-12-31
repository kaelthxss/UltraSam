/* UltraSam - Sam's own saving under ULTRAKILL's rules (D-018; the owner, 2026-10-23: "F6/F9 won't be in the release - a
 * hundred percent", for his debugging behind a variable; in Escape a restart instead of saving and loading; "quit
 * mid-level - start the level over, such are the rules"). The checkpoints on (Checkpoints.h) and us_bQuickSaves 0 -
 * ULTRAKILL's rules:
 *  - Sam's quick save and quick load asked by keys (gam_bQuickSave, gam_bQuickLoad: F6/F9 or whatever the player bound),
 *    his save and load menus by keys (sam_bMenuSave, sam_bMenuLoad: F2/F3) and his autosaves at Croteam's co-op markers
 *    refused - the shell's assignments to them go through their pre-functions, ours;
 *  - kept: Sam's own quick save of a level's start (his autosave as he comes into it - before its first tick in the
 *    player's control: the way back to the level's start after quitting it, the main menu's QUICK LOAD), the
 *    checkpoints' saves (the plugin's own, not by the shell), the plugin's own quick load (death's R, no special save);
 *  - a game loaded from Sam's own saves (his SaveGame folder): the level's start - no checkpoint reached, a new run
 *    (Checkpoints.h, LevelStats.h);
 *  - the game's menu as ULTRAKILL's pause menu (MenuStyle.h).
 * us_bQuickSaves 1 (the owner's debugging) - all Sam's own again. */
#ifndef ULTRASAM_SAVES_H
#define ULTRASAM_SAVES_H

#include "StdH.h"

namespace saves {

extern INDEX us_bQuickSaves;   // 1: Sam's own saving as it was - his quick saves, save menus, autosaves (persistent)

// ULTRAKILL's rules now: the checkpoints on, Sam's own saving off.
BOOL UkRules(void);
// Sam's quick load asked by the plugin itself (death's R with no special save) - let through.
void SamQuickLoad(void);
// Every frame: Sam's four symbols' pre-functions ours (declared by now - the game's and its client's, or later).
void OnFrame(void);
// The plugin's end: their pre-functions as they were.
void Shutdown(void);
CTString Status(void);

}; // namespace

#endif
