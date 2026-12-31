/* UltraSam - Sam's own profiler read (the owner, 2026-10-22: "optimize Sam himself" - and he wants to know the engine):
 * the engine times its frame's parts itself (its _sfStats - world transform, visibility and drawing, models set up and
 * drawn, particles, lens flares, sound updated and mixed, its timer, its main loop, ray casts, shadow maps updated,
 * effect textures, texture binds, the graphics API, the buffer swap) and counts what's in it (triangles, polygons,
 * models, particles, shadows, texture uploads) - its own hud_iStats shows them. Read here each frame (whether the game
 * resets them each frame or never), summed from us_PerfReset; us_Status() - its line ("sam's profile: ..."). */
#ifndef ULTRASAM_SAMPROFILE_H
#define ULTRASAM_SAMPROFILE_H

#include "StdH.h"

namespace samprofile {

// A frame's end (OnFrame): its timers and counters read.
void OnFrame(void);
// The frame just ended, Sam's own: his world's visibility, its polygons drawn, models set up and drawn, his GL calls,
// texture binds, the buffers swapped (ms); the sectors, polygons, detail polygons, triangles, models in it, the textures
// uploaded and their bytes - into af[ITEM_COUNT].
// ...and (ms) his main loop (the game's ticks - its entities' logic, ours in them - its rays not in it), all his ray
// casts, the sound updated and mixed, his timer's handlers
enum Item { VISIBILITY = 0, WORLD, MODELS, API, BINDS, SWAP, SECTORS, POLYGONS, DETAIL, TRIANGLES, MODELCOUNT, UPLOADS,
  UPLOADBYTES, MAINLOOP, RAYCASTS, SOUND, TIMER, ITEM_COUNT };
void Last(FLOAT *af);
// From now.
void Reset(void);
CTString Status(void);

}; // namespace

#endif
