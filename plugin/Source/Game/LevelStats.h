/* UltraSam - a level's end as ULTRAKILL's (its FinalRank: time, kills, style, secrets, their ranks) - the owner, 2026-10-26,
 * its concept: docs/LEVEL_STATS.md. Its first parts: Sam's enemy count audited, and the level's run measured.
 *
 * Sam's total (MusicHolder.CountEnemies at the level's start) is every enemy not a template, and every spawner's "Count
 * total" but a teleporter's - and a spawner only spawns once started (all its kinds wait for a trigger, EStart or
 * EActivate: sent by an entity that points at it), and copies its template (none - nothing). The ones nothing starts, or
 * with no template, count and never come; so do the leftovers of those stopped in play (EStop, a deactivation).
 *
 * The level's end (its world link: Sam's CNetworkLibrary::ChangeLevel, patched) is held for its window, ULTRAKILL's
 * FinalRank (EndWindow.h), the game held still behind it: the next level once it's all there and fire is pressed (the
 * owner, 2026-10-26: "the stats window freezes the level's change" - ULTRAKILL's way, the window in the old level). The
 * game's last levels have none - Sam's ending (cameras, credits, the game's end) - so there the last boss's death ends
 * the run (Ugh-Zan III, the Summoner) and the window comes as the ending takes the player; fire - the ending goes on (the
 * owner, 2026-11-03: "a stats window after the final bosses' kills too - the cutscenes start there"). Its
 * ranks: each number's S, the rest by ULTRAKILL's own levels' ladders (their StatsManagers' ranks over their S, 0-1 to
 * 5-1, read from the player's copy): each S the level's line in Mods\UltraSam\LevelRanks.txt - the kills' by the difficulty (the
 * owner's table, 2026-12-30: how many he killed there on TOURIST, NORMAL, SERIOUS), the time's and the style's his runs' -,
 * else by its enemies: 95 % of the real count, 3 s and 150 points an enemy (ULTRAKILL's levels give 2-5 s and 100-300);
 * the kills' C/B/A 50/78/92 % of their S, the time's 2 / 1.4 / 1.15 x its S, the
 * style's 30/60/85 %. The total: ULTRAKILL's - the three's ranks (D 0 .. S 4) summed less the restarts, a third of it
 * rounded; P - all three S, no restarts, no cheats (the owner, 2026-10-27). */
#ifndef ULTRASAM_LEVELSTATS_H
#define ULTRASAM_LEVELSTATS_H

#include "StdH.h"

namespace levelstats {

extern INDEX us_bEndWindow;   // 1: the level's end window, the level's change held till fire (persistent)
// 1: his view given back while the window's up - Sam's own end of a level wipes his flags, his view a black dummy one
// (LevelStats.cpp ViewBack; 0 - the old way, tests)
extern INDEX us_bEndViewBack;
// Tests, the window's look: its numbers given instead of the run's - "<time s> <kills> <style> <restarts> <no damage 0/1>
// <cheats 0/1> <secrets> <of all>" ("" - the run's)
extern CTString us_strEndTest;

// Sam's level change patched (held for the window).
void Init(void);
// Every frame: the window done and fire pressed - the level changes.
void OnFrame(void);
// The level's change held for the window, or let go and not come yet - or the game's ending let go and the fire that let
// it go still down (the player's fire kept out meanwhile).
BOOL Holding(void);
// The game's last boss dead: his ending plays as Sam made it (its cameras not skipped as a level's intro - Skips.h).
BOOL GameEnding(void);

// Dev: the level's enemies and spawners into the log ("audit: ..."): Sam's total, the enemies placed, the spawners -
// each one's kind, count, template, what points at it (bEach) - and the dead ones (nothing starts them, or no
// template): the total without them.
void Audit(BOOL bEach);

// The level's run - the window's numbers; for now into the log and Mods\UltraSam\LevelRuns.txt as the level ends (the
// owner's calibration runs, 2026-10-26: "make a timer in the logs; I'll run a level once killing the mobs - its time is
// the P rank's"): its time (the player in control: not its intro; a load doesn't take it back - it counts a restart,
// as ULTRAKILL's checkpoints), the enemies dead (anything's kill, as ULTRAKILL counts) against the real total (Sam's
// less the dead spawners' and the stopped ones' leftovers), Sam's own count of his kills, the style points summed,
// secrets, hurt, cheats.
void OnWorldLoad(CWorld *pwo, const CTFileName &fnmWorld);
void OnStep(CEntity *pen);
// Every entity event sent by the entities' logic (Classics Patch's listener - not the engine's own, as its EDeath):
// spawners stopped, Sam's kills, secrets, the level's end (its world link triggered).
void OnSendEvent(CEntity *pen, const CEntityEvent &ee);
// Out of the map (OutOfBounds.h): a tick's time out of every sector, or a return to safe ground - the run marked.
void OnOutOfMap(BOOL bReturned, FLOAT tmOut);
// An enemy dead (its damage's hook: Damage.cpp) - anything's kill, each once.
void OnEnemyDeath(CEntity *penEnemy);
// The game saved: the run's numbers kept with its file - loaded again, they're back (its kills, secrets and style as
// they were then: ULTRAKILL's respawn at a checkpoint; its time, restarts, hurt and cheats go on).
void OnGameSave(const CTFileName &fnmSave);
// The game stopped (to the menu, quit - and a load, before it): the run so far into the log and the file, if any - at
// the next world's load (a save of its level - a restart: the run goes on) or the plugin's end.
void OnGameStop(void);
void Shutdown(void);
// The run so far, one line.
CTString Status(void);
// Tests: the level's end now - its world link triggered by the player (the next level comes).
void TestEnd(CEntity *penPlayer);

}; // namespace

#endif
