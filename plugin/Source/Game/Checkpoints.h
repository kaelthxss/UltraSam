/* UltraSam - ULTRAKILL's checkpoints (D-018, the owner, 2026-10-23: "without checkpoints it's just unreal"; 2026-10-27:
 * "the checkpoints' logic - I'll give the coordinates later"). A special save of the level's run - at its start (its
 * first tick with the player in control: his own play from there) and on each checkpoint reached; death's R loads the
 * last one. The checkpoints: Croteam's own in every level (2026-10-28, his "place them as you think, I'll delete and
 * place") - its co-op respawn points, its Player Markers "Player Start - <n>" (a share of them along the level's way -
 * his "two and a half times fewer: hardcore, but not impassable", us_fCheckpointMarkerShare), each ours at its place
 * facing its way, reached as the level's own trigger makes it the respawn point (PlayerMarker.es - where Sam's single
 * player autosaves:
 * the level's designers' own places, no way round them) or as he comes through its banner; the ones round the level's
 * start spent at it. And placed by hand: Mods\UltraSam\Checkpoints.txt (plugin/Checkpoints.txt), a line each - the
 * level, where (us_Where's numbers), the way through it (he faces it respawned), its width if not ULTRAKILL's;
 * us_CheckpointHere() adds one where the player stands (into Mods\UltraSam\CheckpointsAdded.txt, read with it - the
 * deploy never writes over that one); us_CheckpointDelete() takes the nearest out (Croteam's too) - its line, "- <level>
 * <x> <y> <z>", into the same file after it.
 *
 * As ULTRAKILL's CheckPoint (its code's ways and its data's numbers, D-024): a gate across the way - its Hitbox 10 u
 * wide, 20 u high, 1 u thick - reached as he comes into it (its OnTriggerEnter: one put where he stands is his once he's
 * gone out and come through), then spent; over it its graphic - CHECKPOINT on a magenta band 10 x 2 u, 2.3 u up, added
 * (it shines by itself), seen from the way it's come at only - and its pink light; reached: the graphic off, its
 * activateEffect at him (sparks, a ring along the floor, a flash of light, its sound - tools/extract_particles.py,
 * extract_ultrakill_audio.py: the player's own ULTRAKILL's). The respawn at it: at its place facing its way, still,
 * health full (its NewMovement.Respawn); the run's kills and style as they were at it, its time going on, a restart
 * counted (LevelStats: the run's numbers kept with each save). The special save: Mods\UltraSam\Checkpoint.sav
 * (CLAUDE.md rule 5); the level's start kept apart too (LevelStart.sav - ULTRAKILL's RESTART MISSION). Sam's own saving
 * meanwhile: Saves.h. Single player (D-005). */
#ifndef ULTRASAM_CHECKPOINTS_H
#define ULTRASAM_CHECKPOINTS_H

#include "StdH.h"

namespace checkpoints {

extern INDEX us_bCheckpoints;   // 1: the special saves, death's R to the last one (persistent)
extern INDEX us_bCheckpointLight;   // 1: the banners' pink light on while he's near (a dynamic light of Sam's each)
// 1: the candidates' numbers in the world - Croteam's own co-op respawn points of the level (its Player Markers, their
// numbers; Mods\UltraSam\CheckpointCandidates.txt), for the owner to pick from: us_CheckpointTake("6 11 17")
extern INDEX us_bCheckpointCandidates;
// 1: Croteam's markers checkpoints - read as a level's loaded (off in a test run: its checks place their own)
extern INDEX us_bCheckpointMarkers;
// the share of them taken, evenly along the level's way (the last always): 0.4 - the owner's "two and a half times fewer"
extern FLOAT us_fCheckpointMarkerShare;

// A world loaded: a level's own start - its checkpoints read, none reached; the special save loaded - the respawn
// due; another save of the same level - all as it was.
void OnWorldLoad(CWorld *pwo, const CTFileName &fnmWorld);
// Every tick (the player's): the respawn put through, the level's start saved, a checkpoint reached; the near banners'
// lights kept on.
void OnStep(CEntity *penPlayer);
// Every frame: a special save asked - made (between the ticks).
void OnFrame(void);
// After the view: the banners of the ones not reached yet.
void OnRenderView(CWorld &wo, CAnyProjection3D &apr, CDrawPort *pdp);
// Death's R, the pause menu's CHECKPOINT: the last special save loaded (FALSE - none: Sam's quick load then).
BOOL Restart(void);
// The pause menu's RESTART MISSION: the level's start loaded (its special save's copy, Mods\UltraSam\LevelStart.sav) -
// its checkpoints none reached, its run a new one (FALSE - none of this level's kept yet).
BOOL RestartLevel(void);
// A game loaded (its file) that starts its level over: RESTART MISSION's save - or, under ULTRAKILL's rules (Saves.h),
// one of Sam's own (his save folder's: quitting mid-level starts the level over, the owner).
BOOL StartsOver(const CTFileName &fnmLoaded);
// The level's start not saved yet (its first tick in the player's control to come).
BOOL StartDue(void);
// A special save of the run there, the level's start kept (RESTART MISSION's); a checkpoint reached and saved
// (the pause menu's CHECKPOINT - ULTRAKILL's is dim till then: its PauseMenu, StatsManager.currentCheckPoint).
BOOL HaveSave(void);
BOOL HaveStart(void);
BOOL Reached(void);
// Dev: a checkpoint where the player stands (and the way he faces) - into the table and the level's list, its line
// into the log.
void AddHere(CEntity *penPlayer);
// Dev: the level's candidates by their numbers ("6 11 17") made checkpoints - at each one's place facing its way, as
// AddHere; a number not there said so in the log.
void Take(CEntity *penPlayer, const char *strNumbers);
// Dev: the level's checkpoint nearest the player (20 m at most) out - Croteam's or the table's; its line into the game's
// table (the next loads read it out too), what it was into the log.
void DeleteNear(CEntity *penPlayer);
// Every frame, over the picture: the candidates' numbers (us_bCheckpointCandidates), where OnRenderView found them.
void DrawLabels(CDrawPort *pdp);
CTString Status(void);

}; // namespace

#endif
