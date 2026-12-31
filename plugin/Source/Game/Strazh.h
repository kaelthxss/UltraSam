/* UltraSam - the guard ("strazh"; the owner, 2026-11-27: "let's make 0.3.1 with a guard - the tester plays, I send you
 * the file"). A tester's PC we can't measure: down to 20 fps when he flies over TSE's maps, and it stays after he lands
 * (docs/PERF.md item 15). What each second of play cost there goes to Mods\UltraSam\Strazh.txt (the two sessions before:
 * Strazh_1.txt, Strazh_2.txt) - in the players' build too, nothing in the console; us_bStrazh 0: none written.
 * Its head: our version, the CPU, its threads, the memory, the graphics card (GL's vendor, renderer, version), its video
 * memory, the screen, Sam's settings that weigh on his drawing, ours. A line a second of play (the menu, a pause not
 * counted): the frames, the slowest, those over 33 ms; ours (on Sam's thread; the helper's apart); Sam's - his ticks and
 * the frame shown (the wait for the graphics card shows here), his world, his rest - and his own breakdown of the world
 * (visibility, polygons drawn, models, his GL calls, texture binds, the buffers swapped); what's in view (sectors,
 * polygons, detail polygons, triangles, models, textures uploaded); the eyes (where, in a sector or not); the graphics
 * card's free memory (AMD's and NVIDIA's own GL query); his shadow maps cached; the game's memory. A frame over 100 ms:
 * a line of its own. A level's load: a line. */
#ifndef ULTRASAM_STRAZH_H
#define ULTRASAM_STRAZH_H

#include "StdH.h"

namespace strazh {

extern INDEX us_bStrazh;   // 1 (default): the file written

// Our version, for its head (the plugin's start).
void Init(const char *strVersion);

// The frame just ended (OnFrame, after perf's and Sam's profile's): counted, a second's line when one's gone by.
void OnFrame(CDrawPort *pdp);
// A view drawn: where the eyes were.
void NoteView(CAnyProjection3D &apr);
// An event written as it happened, with its time (a player's numbers gone wild - Finite.h): 40 a session at most.
void Note(const CTString &str);
// A level loaded (a new world or a saved game).
void OnWorldLoad(const CTFileName &fnm);
// The file closed (the plugin's end).
void Shutdown(void);

}; // namespace

#endif
