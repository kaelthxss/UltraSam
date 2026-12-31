/* UltraSam - the level's end window as ULTRAKILL's FinalRank (the owner, 2026-10-26: "the stats window freezes the level's
 * change"; docs/LEVEL_STATS.md). Its panels on its FinishCanvas - 880 x 800 of its units a unit ahead of the HUD camera,
 * 0.002 a unit (its HUD prefab), bobbing 0.15 down and back at 0.01 a second - appear one by one in its data's order: the
 * title (the level's name, the difficulty), TIME, KILLS and STYLE - each counted up (the time at 20 s a second + 1.5 x
 * what's left, kills 45 a second, style 4500), then its rank's box and letter (the box flashing white, gone in 1 s) - the
 * extra lines (restarts, no damage, cheats), the total rank (its flash gone in 2 s), SECRETS (a square lit each 0.25 s).
 * A step each 0.25 s, 0.5 after a count or a letter, 1 after the total (its code's numbers, D-024: FinalRank). Its panels
 * open as the HUD's do (across, then up). Fire while it comes: the rest at once (a step each 0.01 s, no counting); fire
 * once it's all there: the next level (LevelStats holds Sam's level change till then, the game held still behind it -
 * TimeStop's Hold). Real time; drawn in the HUD's pass (Hud.cpp), not under the menu, its time stopped while that's up.
 * Not here: its challenge (Sam's levels have none), its leaderboard, its P points (the shop's money - not asked for). */
#ifndef ULTRASAM_ENDWINDOW_H
#define ULTRASAM_ENDWINDOW_H

#include "StdH.h"

namespace endwindow {

extern INDEX us_iTestFire;   // tests: fire presses to come, one a frame

// What it shows. Ranks: 0 D .. 4 S; the total's 5 - P.
struct Result {
  CTString strTitle, strDifficulty;
  FLOAT tmTime;
  INDEX iTimeRank;
  INDEX ctKills, iKillsRank;
  INDEX ctStyle, iStyleRank;
  INDEX iTotal;
  INDEX ctRestarts;
  BOOL bNoDamage, bCheats;
  INDEX ctSecrets, ctSecretsAll;
};

// Up from now with these.
void Open(const Result &r);
// Gone (the level left, a load, the game stopped).
void Close(void);
BOOL Up(void);
// All of it there and fire pressed: the level may go on.
BOOL WantsNext(void);
// Every frame: its steps by real time, the fire read.
void OnFrame(void);
// The HUD's pass (Hud.cpp): drawn.
void Draw(void);
CTString Status(void);

}; // namespace

#endif
