/* UltraSam - Sam's lerp between the ticks counted in whole ticks: his CSessionState::SetLerpFactor without the error his
 * float game time gets far into one game (the owner's stream, 2026-11-15: all of TFE in one game, the Great Pyramid
 * "heavy" at game time ~10300 s). Only the picture between the ticks: no tick, wait or timer of the game's logic changes.
 *   us_bEvenLerp (1) - ours; 0 - Sam's own (to compare)
 *   us_bEvenLerpCheck - Sam's own runs, ours beside it on copies of his anchors: how far apart (us_Status) */
#ifndef ULTRASAM_EVENLERP_H
#define ULTRASAM_EVENLERP_H

#include "StdH.h"

namespace evenlerp {

extern INDEX us_bEvenLerp;
extern INDEX us_bEvenLerpCheck;
extern INDEX us_iEvenLerpLog;   // tests: frames still to log (each one's factor, tick, anchor)

// Sam's CSessionState::SetLerpFactor patched.
void Init(void);
CTString Status(void);

}; // namespace

#endif
