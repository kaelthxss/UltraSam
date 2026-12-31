/* UltraSam - out of the map: the player in none of its sectors, Sam's weightless OOB (no sector, no gravity - every clip
 * of the owner's ended so; ours falls on, V1's gravity is his own) - brought back to the last safe ground, as
 * ULTRAKILL's OutOfBounds brings him back: his velocity zeroed, off a rocket he rode, "Whoops, sorry about that.", no
 * damage (its code - D-024; its checkpoint ours the ground he last stood on). The owner's design, 2026-10-24/26: the
 * restricted mode forbids only the flight outside the world - a clip through a wall into the next room (a tick or two
 * out of the sectors' volumes) stays, so does every shortcut inside; the unrestricted one lets all be, and the level's
 * run is marked (LevelStats.h). docs/MECHANICS.md "Вылет за карту". */
#ifndef ULTRASAM_OUTOFBOUNDS_H
#define ULTRASAM_OUTOFBOUNDS_H

#include "StdH.h"

namespace oob {

extern INDEX us_iOobMode;     // 1: out of the map brought back (restricted); 0: let be, the run marked (speedruns)
extern FLOAT us_fOobGrace;    // s out of every sector before he's brought back (a clip through a wall takes a tick or two)
extern FLOAT us_fOobBack;     // s before he left the sectors the ground he's brought to was stood on at least
extern INDEX us_bOobDark;     // 1: restricted - the world not drawn while his eyes are out of the map (black)
extern INDEX us_bOobFlushShadows;   // 1: Sam's shadow cache grown out there let go when the eyes are in again

// The plugin's start: the engine's move (DoMoving) hooked - his move leaving his place "not a number" undone (Finite.h).
void Init(void);
// The plugin's end: the moving brushes' vtable cell (their force, D-065) given back.
void Shutdown(void);
// A world loaded: its safe ground forgotten.
void Reset(void);
// Every tick (UltraSam on): the safe ground noted, the time out of the map counted, he brought back.
void OnStep(CEntity *penPlayer);
// Before Sam draws a frame (bOn: UltraSam on): the eyes out of the player's sectors - Sam draws the whole level from
// there (docs/PERF.md 10); restricted, it's not drawn at all (black); his shadow cache grown out there let go after.
void OnPreDraw(CDrawPort *pdp, BOOL bOn);
// Sam's switches given back (a world gone, UltraSam off).
void ViewReset(void);
// The player's sectors now (0: out of the map).
INDEX Sectors(CEntity *penPlayer);
// Where the eyes were the last frame drawn: 1 his sector, 2 another of the world's, 0 none (out of the map), -1 not known.
INDEX EyesIn(void);
CTString Status(void);

}; // namespace

#endif
