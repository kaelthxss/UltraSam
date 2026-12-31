/* UltraSam - Sam's enemies as many as a Serious co-op game has them, on every difficulty (D-069 - Sam's side, ours by
 * D-067; the owner, 2026-11-28: "on all maps, all difficulties, the Multiplayer and Serious flags: the most enemies...
 * on Tourist with Serious's spawns there'll just be more of them, their damage and speed the Tourist's - more meat").
 * At a level's start the engine reads the level's file and deletes every entity whose spawn flags don't fit the game's
 * difficulty and mode (CWorld::FilterEntitiesBySpawnFlags - the editor's Tourist / Easy / Normal / Hard / Serious and
 * Single / Co-op / Deathmatch boxes). Just before it the enemies and their spawners a Serious co-op game keeps are given
 * the game's own flags too - kept; nothing else: the level's flow (its triggers, doors, teleports, cameras, secrets) as
 * single player has it (the owner: "everything stays as in single" - a co-op game has teleports of its own, its own
 * level's end, no cutscenes). The spawners' "Double in serious mode" (their group and total x2 on Serious) on every
 * difficulty; their "Template for Serious" (another enemy on Serious) not (the owner: "no swaps"). The enemies' damage
 * and speed the difficulty's, as Sam has them. A level's start only (a new one, its restart): a save keeps its world.
 * Counted (2026-11-28, the levels' files): TFE's 15 levels - 801 spawners more than single player on Normal, 784 of them
 * set going by single player's own triggers (Metropolis 334 + 83, Karnak 356 + 126, Sacred Yards 102 + 93); TSE's 13 -
 * 301, 287 of them. */
#ifndef ULTRASAM_SERIOUSCOOP_H
#define ULTRASAM_SERIOUSCOOP_H

#include "StdH.h"

namespace seriouscoop {

extern INDEX us_bSeriousCoopSpawns;   // 1: Serious co-op's enemies on every difficulty (the player's, persistent)

// The level played begun with them (the setting as it started, not as it's now)
BOOL AtStart(void);
// CWorld::FilterEntitiesBySpawnFlags patched (FALSE: not - the difficulty's own enemies)
BOOL Init(void);
CTString Status(void);

}; // namespace

#endif
